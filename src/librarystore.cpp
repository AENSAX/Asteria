#include "librarystore.h"
#include "libraryschema.h"
#include "sqlhelpers.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryFile>
#include <QThread>
#include <QUuid>
#include <QVariant>

#include <stdexcept>
#include <utility>

namespace {
using LibrarySql::fail;
using LibrarySql::query;

void ensureDirectory(const QString &path)
{
    if (!QDir().mkpath(path))
        fail(QStringLiteral("无法创建收藏库目录：%1").arg(path));
}

void checkInterruption()
{
    if (QThread::currentThread()->isInterruptionRequested())
        fail(QStringLiteral("导入已取消"));
}

struct DecodedImage {
    QSize originalSize;
    QImage thumbnail;
    QString extension;
    QString mimeType;
};

DecodedImage decodeImage(const QString &path)
{
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const auto format = reader.format().toLower();
    QString extension;
    QString mime;
    if (format == "jpeg" || format == "jpg") {
        extension = QStringLiteral("jpg");
        mime = QStringLiteral("image/jpeg");
    } else if (format == "tiff" || format == "tif") {
        extension = QStringLiteral("tiff");
        mime = QStringLiteral("image/tiff");
    } else if (format == "png" || format == "webp" || format == "gif" || format == "bmp") {
        extension = QString::fromLatin1(format);
        mime = QStringLiteral("image/") + extension;
    } else {
        fail(QStringLiteral("不支持或无法识别的图片格式"));
    }

    const QSize sourceSize = reader.size();
    if (!sourceSize.isValid())
        fail(QStringLiteral("无法读取图片尺寸：%1").arg(reader.errorString()));
    QSize originalSize = sourceSize;
    if (reader.transformation().testFlag(QImageIOHandler::TransformationRotate90))
        originalSize.transpose();
    if (sourceSize.width() > 640 || sourceSize.height() > 640)
        reader.setScaledSize(sourceSize.scaled(640, 640, Qt::KeepAspectRatio));
    QImage thumbnail = reader.read();
    if (thumbnail.isNull())
        fail(QStringLiteral("图片解码失败：%1").arg(reader.errorString()));
    if (thumbnail.width() > 640 || thumbnail.height() > 640)
        thumbnail = thumbnail.scaled(640, 640, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return {originalSize, std::move(thumbnail), extension, mime};
}

bool readableThumbnail(const QString &path)
{
    QImageReader reader(path);
    return reader.canRead();
}

void saveThumbnail(const QImage &image, const QString &path)
{
    ensureDirectory(QFileInfo(path).absolutePath());
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly))
        fail(QStringLiteral("无法写入缩略图：%1").arg(output.errorString()));
    if (!image.save(&output, "PNG"))
        fail(QStringLiteral("缩略图编码失败"));
    if (!output.commit())
        fail(QStringLiteral("无法保存缩略图：%1").arg(output.errorString()));
}
} // namespace

LibraryStore::LibraryStore(QString directory)
    : m_directory(QDir(directory).absolutePath()),
      m_connectionName(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      m_lock(QDir(m_directory).filePath(QStringLiteral("library.lock")))
{
}

LibraryStore::~LibraryStore()
{
    if (m_database.isValid()) {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

QString LibraryStore::databasePath() const
{
    return QDir(m_directory).filePath(QStringLiteral("library.sqlite3"));
}

QString LibraryStore::thumbnailPath(const QByteArray &hash) const
{
    const QString hex = QString::fromLatin1(hash.toHex());
    return QDir(m_thumbnailDirectory).filePath(QStringLiteral("%1/%2.png").arg(hex.left(2), hex));
}

void LibraryStore::open()
{
    ensureDirectory(m_directory);
    // Protect the combined filesystem/SQL import from concurrent app instances.
    m_lock.setStaleLockTime(0);
    if (!m_lock.tryLock(0))
        fail(QStringLiteral("收藏库已被另一实例占用，或目录不可写"));
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(databasePath());
    m_database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!m_database.open())
        fail(QStringLiteral("无法打开收藏库：%1").arg(m_database.lastError().text()));
    query(m_database, QStringLiteral("PRAGMA foreign_keys = ON"));
    query(m_database, QStringLiteral("PRAGMA synchronous = FULL"));
    // Reject unsupported identities before changing their persistent journal mode.
    LibrarySchema::initialize(m_database);
    query(m_database, QStringLiteral("PRAGMA journal_mode = WAL"));
    ensureDirectory(QDir(m_directory).filePath(QStringLiteral("staging")));
    m_mediaDirectory = QDir(m_directory).filePath(QStringLiteral("media"));
    m_thumbnailDirectory = QDir(m_directory).filePath(QStringLiteral("thumbnails"));
    auto settings = query(m_database, QStringLiteral("SELECT key, value FROM library_settings"));
    while (settings.next()) {
        if (settings.value(0).toString() == "media_root") m_mediaDirectory = settings.value(1).toString();
        if (settings.value(0).toString() == "thumbnail_root") m_thumbnailDirectory = settings.value(1).toString();
    }
    recoverFileOperations();
}

qint64 LibraryStore::createImportTask()
{
    checkInterruption();
    LibrarySql::Transaction transaction(m_database);
    const auto inserted = query(m_database, "INSERT INTO import_tasks(started_at) VALUES (?)",
                                {QDateTime::currentMSecsSinceEpoch()});
    const auto id = inserted.lastInsertId().toLongLong();
    checkInterruption();
    transaction.commit();
    return id;
}

ImportOutcome LibraryStore::importImage(const QString &sourcePath, qint64 importTaskId,
                                       const QString &sourceUrl, const QString &originalName)
{
    checkInterruption();
    if (importTaskId <= 0)
        fail(QStringLiteral("导入任务编号无效"));
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly))
        fail(QStringLiteral("无法读取文件：%1").arg(source.errorString()));
    QTemporaryFile staging(QDir(m_directory).filePath(QStringLiteral("staging/import-XXXXXX")));
    if (!staging.open())
        fail(QStringLiteral("无法创建导入临时文件：%1").arg(staging.errorString()));

    QCryptographicHash hasher(QCryptographicHash::Sha256);
    QByteArray buffer(1024 * 1024, Qt::Uninitialized);
    qint64 sizeBytes = 0;
    while (true) {
        checkInterruption();
        const qint64 bytes = source.read(buffer.data(), buffer.size());
        if (bytes < 0)
            fail(QStringLiteral("读取文件失败：%1").arg(source.errorString()));
        if (bytes == 0)
            break;
        if (staging.write(buffer.constData(), bytes) != bytes)
            fail(QStringLiteral("写入导入临时文件失败：%1").arg(staging.errorString()));
        hasher.addData(QByteArrayView(buffer.constData(), bytes));
        sizeBytes += bytes;
    }
    source.close();
    if (!staging.flush())
        fail(QStringLiteral("保存导入临时文件失败：%1").arg(staging.errorString()));
    staging.close();

    const QByteArray hash = hasher.result();
    const QString hex = QString::fromLatin1(hash.toHex());
    const QString cachePath = thumbnailPath(hash);
    qint64 fileId = 0;
    QString relativePath;
    {
        auto result = query(m_database, QStringLiteral("SELECT id, relative_path FROM files WHERE sha256 = ?"), {hash});
        if (result.next()) {
            fileId = result.value(0).toLongLong();
            relativePath = result.value(1).toString();
        }
    }
    const bool existingFile = fileId != 0;
    qint64 existingPost = 0;
    if (existingFile) {
        auto result = query(m_database, QStringLiteral("SELECT id FROM posts WHERE file_id = ? ORDER BY id LIMIT 1"), {fileId});
        if (result.next()) existingPost = result.value(0).toLongLong();
    }
    const auto addSource = [&](qint64 id) {
        if (!sourceUrl.isEmpty())
            query(m_database, "INSERT OR IGNORE INTO post_sources(post_id,position,value) "
                "VALUES(?,(SELECT COALESCE(MAX(position),-1)+1 FROM post_sources WHERE post_id=?),?)", {id,id,sourceUrl});
    };
    const auto duplicate = [&] {
        if (sourceUrl.isEmpty()) return ImportOutcome{existingPost, false};
        LibrarySql::Transaction transaction(m_database);
        addSource(existingPost);
        checkInterruption();
        transaction.commit();
        return ImportOutcome{existingPost, false};
    };
    if (existingPost && QFileInfo::exists(originalPath(relativePath))
                     && readableThumbnail(cachePath))
        return duplicate();

    const auto decoded = decodeImage(staging.fileName());
    checkInterruption();
    if (!existingFile)
        relativePath = QStringLiteral("%1/%2.%3").arg(hex.left(2), hex, decoded.extension);
    const QString originalPath = this->originalPath(relativePath);
    bool createdOriginal = false;
    bool createdThumbnail = false;
    try {
        ensureDirectory(QFileInfo(originalPath).absolutePath());
        if (!QFileInfo::exists(originalPath)) {
            if (staging.rename(originalPath)) {
                staging.setAutoRemove(false);
            } else {
                // QTemporaryFile renames can fail across volumes after relocating
                // originals. Keep a same-directory atomic destination in that case.
                QFile input(staging.fileName());
                QSaveFile output(originalPath);
                if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
                    fail(QStringLiteral("无法将文件保存到收藏库"));
                while (!input.atEnd()) {
                    checkInterruption();
                    const auto chunk=input.read(1024*1024);
                    if ((chunk.isEmpty() && input.error()!=QFileDevice::NoError) || output.write(chunk)!=chunk.size())
                        fail(QStringLiteral("复制原文件失败"));
                }
                if (!output.commit())fail(QStringLiteral("无法保存原文件：%1").arg(output.errorString()));
            }
            createdOriginal = true;
        }
        if (!readableThumbnail(cachePath)) {
            createdThumbnail = !QFileInfo::exists(cachePath);
            saveThumbnail(decoded.thumbnail, cachePath);
        }
        if (existingPost)
            return duplicate();

        LibrarySql::Transaction transaction(m_database);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (!existingFile) {
            auto result = query(m_database, QStringLiteral(R"sql(
                INSERT INTO files (sha256, relative_path, mime_type, extension, size_bytes, width, height)
                VALUES (?, ?, ?, ?, ?, ?, ?)
            )sql"), {hash, relativePath, decoded.mimeType, decoded.extension, sizeBytes,
                     decoded.originalSize.width(), decoded.originalSize.height()});
            fileId = result.lastInsertId().toLongLong();
        }
        const auto name = originalName.isEmpty() ? QFileInfo(sourcePath).fileName() : originalName;
        const auto inserted = query(m_database, QStringLiteral(R"sql(
            INSERT INTO posts (file_id, original_name, imported_at, import_task_id,sort_order) VALUES (?, ?, ?, ?, (SELECT COALESCE(MAX(sort_order),0)+1024 FROM posts))
        )sql"), {fileId, name, now, importTaskId});
        const auto postId = inserted.lastInsertId().toLongLong();
        addSource(postId);
        checkInterruption();
        transaction.commit();
        return {postId, true};
    } catch (...) {
        // Only remove artifacts created by this attempt and not previously referenced.
        if (!existingFile) {
            if (createdOriginal)
                QFile::remove(originalPath);
            if (createdThumbnail)
                QFile::remove(cachePath);
        }
        throw;
    }
}

PostPage LibraryStore::page(int offset, int limit, const CollectionQuery &filter, int knownTotal)
{
    if (offset < 0 || limit < 1 || limit > 1000) fail(QStringLiteral("分页参数无效"));
    const auto condition = compileCollectionQuery(filter);
    PostPage page;
    if (knownTotal < 0) {
        auto count = query(m_database, "SELECT COUNT(*) FROM posts p WHERE " + condition.where, condition.values);
        count.next(); page.totalCount = count.value(0).toInt();
    } else page.totalCount = knownTotal;
    auto args = condition.values; args << limit << offset;
    auto result = query(m_database, QStringLiteral(
        "SELECT p.id,p.original_name,f.sha256,p.rating,p.trashed_at "
        "FROM posts p JOIN files f ON f.id=p.file_id WHERE ") + condition.where + " ORDER BY " + collectionOrderBy(filter) + " LIMIT ? OFFSET ?", args);
    while (result.next()) {
        const auto path = thumbnailPath(result.value(2).toByteArray());
        page.records.append({result.value(0).toLongLong(), result.value(1).toString(), QUrl::fromLocalFile(path),
                             result.value(3).toString(),!result.value(4).isNull()});
    }
    return page;
}

int LibraryStore::positionOf(qint64 id, const CollectionQuery &filter)
{
    const auto condition = compileCollectionQuery(filter);
    auto args = condition.values; args << id;
    const auto orderKey = collectionOrderKey(filter);
    auto exists = query(m_database, "SELECT " + orderKey + " FROM posts p WHERE (" + condition.where + ") AND p.id=?", args);
    if (!exists.next()) return -1;
    const auto key = exists.value(0).toLongLong(); exists.finish();
    args = condition.values; args << key << id;
    auto count = query(m_database, "SELECT COUNT(*) FROM posts p WHERE (" + condition.where
        + ") AND (" + orderKey + ",p.id)>(?,?)", args);
    count.next(); return count.value(0).toInt();
}

QStringList LibraryStore::suggestTags(const QString &prefix)
{
    auto escaped = prefix.left(256);
    escaped.replace("\\", "\\\\"); escaped.replace("%", "\\%"); escaped.replace("_", "\\_");
    escaped += '%';
    const auto exact = prefix.left(256);
    auto rows = query(m_database, QStringLiteral(
        "SELECT CASE WHEN n.id=0 THEN t.name ELSE n.name||':'||t.name END AS full_name "
        "FROM tags t JOIN tag_namespaces n ON n.id=t.namespace_id "
        "WHERE (full_name LIKE ? ESCAPE '\\' OR t.name LIKE ? ESCAPE '\\') "
        "ORDER BY (full_name=? COLLATE NOCASE OR t.name=? COLLATE NOCASE) DESC, "
        "EXISTS(SELECT 1 FROM post_tags pt WHERE pt.tag_id=t.id) DESC, full_name COLLATE NOCASE LIMIT 20"),
        {escaped, escaped, exact, exact});
    QStringList result;
    while (rows.next()) result << rows.value(0).toString();
    return result;
}

QStringList LibraryStore::tagsInCreationOrder(int limit)
{
    if (limit < 0 || limit > 1000) fail(QStringLiteral("标签读取数量无效"));
    if (limit == 0) return {};
    auto rows = query(m_database,
        "SELECT CASE WHEN n.id=0 THEN t.name ELSE n.name||':'||t.name END "
        "FROM tags t JOIN tag_namespaces n ON n.id=t.namespace_id ORDER BY t.id DESC LIMIT ?", {limit});
    QStringList result;
    while (rows.next()) {
        if (QThread::currentThread()->isInterruptionRequested()) return {};
        result.append(rows.value(0).toString());
    }
    return result;
}

QUrl LibraryStore::ensureThumbnail(qint64 postId)
{
    auto row = query(m_database, QStringLiteral("SELECT f.sha256,f.relative_path FROM files f JOIN posts p ON p.file_id=f.id WHERE p.id=?"),{postId});
    if (!row.next()) fail(QStringLiteral("帖子不存在"));
    const auto path = thumbnailPath(row.value(0).toByteArray());
    if (readableThumbnail(path)) return {};
    const auto decoded = decodeImage(originalPath(row.value(1).toString()));
    saveThumbnail(decoded.thumbnail,path);
    QUrl url=QUrl::fromLocalFile(path); url.setFragment(QUuid::createUuid().toString(QUuid::WithoutBraces)); return url;
}

QStringList LibraryStore::namespaces()
{
    auto rows = query(m_database, "SELECT name FROM tag_namespaces WHERE id>0 ORDER BY name COLLATE NOCASE,id");
    QStringList result;
    while (rows.next()) result.append(rows.value(0).toString());
    return result;
}
