#include "librarystore.h"
#include "sqlhelpers.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QSet>
#include <QUuid>

namespace
{
using LibrarySql::fail;
using LibrarySql::query;
QString clean(const QString &path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}
bool inside(const QString &path, const QString &root)
{
    return clean(path).startsWith(clean(root) + '/', Qt::CaseInsensitive);
}
void safePath(const QString &path, const QString &root)
{
    if (!inside(path, root))
        fail(QStringLiteral("文件路径超出存储目录"));
    for (QFileInfo part(path); inside(part.absoluteFilePath(), root); part.setFile(part.absolutePath()))
        if (part.isSymLink())
            fail(QStringLiteral("存储路径不能包含符号链接"));
}
QByteArray digest(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(QStringLiteral("无法读取文件：%1").arg(path));
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        fail(QStringLiteral("无法校验文件：%1").arg(path));
    return hash.result();
}
void writeJournal(const QString &path, const QJsonObject &object)
{
    QSaveFile file(path);
    const auto bytes = QJsonDocument(object).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        fail(QStringLiteral("无法保存文件操作日志"));
}
} // namespace

QString LibraryStore::mediaDirectory() const
{
    return m_mediaDirectory;
}
QString LibraryStore::thumbnailDirectory() const
{
    return m_thumbnailDirectory;
}
QString LibraryStore::originalPath(const QString &relativePath) const
{
    if (relativePath.isEmpty() || QDir::isAbsolutePath(relativePath) || QDir::cleanPath(relativePath)!=relativePath)
        fail(QStringLiteral("原文件路径无效"));
    const auto path = QDir(m_mediaDirectory).filePath(relativePath);
    safePath(path, m_mediaDirectory);
    return path;
}

void LibraryStore::setTrashed(qint64 id, bool trashed)
{
    auto result = query(m_database, "UPDATE posts SET trashed_at=? WHERE id=?",
                        {trashed ? QVariant(QDateTime::currentMSecsSinceEpoch()) : QVariant(), id});
    if (result.numRowsAffected() != 1)
        fail(QStringLiteral("帖子不存在"));
}

int LibraryStore::restoreSelection(const PostRanges &ranges, const CollectionQuery &filter)
{
    LibrarySql::Transaction transaction(m_database);
    const auto selection = resolveSelection(ranges, filter);
    QStringList placeholders;
    QVariantList ids;
    for (const auto id : selection.trashed) { placeholders.append("?"); ids.append(id); }
    int restored = 0;
    if (QThread::currentThread()->isInterruptionRequested()) fail(QStringLiteral("还原已取消"));
    if (!ids.isEmpty()) {
        auto result = query(m_database, "UPDATE posts SET trashed_at=NULL WHERE trashed_at IS NOT NULL AND id IN ("
                            + placeholders.join(',') + ')', ids);
        restored = int(result.numRowsAffected());
    }
    if (QThread::currentThread()->isInterruptionRequested()) fail(QStringLiteral("还原已取消"));
    transaction.commit();
    return restored;
}

// A journal survives crashes between filesystem renames and the database commit.
// Recovery rolls back uncommitted deletes, and finishes committed ones.
void LibraryStore::recoverFileOperations()
{
    const QDir staging(QDir(m_directory).filePath("staging"));
    // Migration commits a single root setting. Before that point discard only
    // the manifest's destination copies; afterwards finish cleaning the source.
    QFile migration(staging.filePath("migration.json"));
    if (migration.exists()) {
        if (!migration.open(QIODevice::ReadOnly))
            fail(QStringLiteral("无法读取迁移日志"));
        const auto object = QJsonDocument::fromJson(migration.readAll()).object();
        migration.close();
        const auto source = object.value("source").toString(), target = object.value("target").toString();
        const auto active = object.value("originals").toBool() ? m_mediaDirectory : m_thumbnailDirectory;
        if (source.isEmpty() || target.isEmpty() || inside(source, target) || inside(target, source) ||
            source.compare(target, Qt::CaseInsensitive) == 0 || !object.value("files").isArray())
            fail(QStringLiteral("迁移日志无效"));
        const bool committed = clean(active).compare(clean(target), Qt::CaseInsensitive) == 0;
        for (const auto &entry : object.value("files").toArray()) {
            const auto file = entry.toObject();
            const auto relative = file.value("relative").toString();
            const auto from = QDir(source).filePath(relative), to = QDir(target).filePath(relative);
            safePath(from, source);
            safePath(to, target);
            const auto discard = committed ? from : to;
            if (!QFileInfo::exists(discard))
                continue;
            if (committed && digest(to) != QByteArray::fromHex(file.value("hash").toString().toLatin1()))
                fail(QStringLiteral("迁移目标校验失败，已保留旧文件"));
            if (!QFile::remove(discard))
                fail(QStringLiteral("无法清理迁移文件：%1").arg(discard));
            QDir(committed ? source : target).rmdir(QFileInfo(relative).path());
        }
        if (!QFile::remove(migration.fileName()))
            fail(QStringLiteral("无法清理迁移日志"));
    }
    for (const auto &name : staging.entryList({"delete-*.json"}, QDir::Files)) {
        QFile journal(staging.filePath(name));
        if (!journal.open(QIODevice::ReadOnly))
            fail(QStringLiteral("无法读取删除日志"));
        const auto doc = QJsonDocument::fromJson(journal.readAll());
        journal.close();
        const auto object = doc.object();
        const auto id = object.value("id").toString().toLongLong();
        if (!id || !object.value("files").isArray())
            fail(QStringLiteral("删除日志无效"));
        auto exists = query(m_database, "SELECT 1 FROM posts WHERE id=?", {id});
        const bool restore = exists.next();
        exists.finish();
        for (const auto &entry : object.value("files").toArray()) {
            const auto file = entry.toObject();
            const auto path = file.value("path").toString();
            const auto hidden = file.value("hidden").toString();
            const auto root = file.value("original").toBool() ? m_mediaDirectory : m_thumbnailDirectory;
            safePath(path, root);
            safePath(hidden, root);
            if (!hidden.startsWith(path + ".asteria-delete-"))
                fail(QStringLiteral("删除日志路径无效"));
            if (!QFileInfo::exists(hidden))
                continue;
            if (restore ? !QFile::rename(hidden, path) : !QFile::remove(hidden))
                fail(QStringLiteral("无法恢复文件操作：%1").arg(path));
        }
        if (!QFile::remove(journal.fileName()))
            fail(QStringLiteral("无法清理删除日志"));
    }
}

QString LibraryStore::permanentlyDelete(qint64 id)
{
    recoverFileOperations();
    auto row = query(
        m_database,
        "SELECT p.file_id,p.trashed_at,f.relative_path,f.sha256 FROM posts p JOIN files f ON f.id=p.file_id WHERE "
        "p.id=?",
        {id});
    if (!row.next())
        fail(QStringLiteral("帖子不存在"));
    if (row.value(1).isNull())
        fail(QStringLiteral("请先将文件放入回收站"));
    const auto fileId = row.value(0).toLongLong();
    const auto original = originalPath(row.value(2).toString());
    const auto thumbnail = thumbnailPath(row.value(3).toByteArray());
    row.finish();
    auto count = query(m_database, "SELECT COUNT(*) FROM posts WHERE file_id=?", {fileId});
    count.next();
    const bool lastReference = count.value(0).toInt() == 1;
    count.finish();
    const auto suffix = ".asteria-delete-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QJsonArray files;
    if (lastReference) {
        for (const auto &path : {original, thumbnail}) {
            safePath(path, path == original ? m_mediaDirectory : m_thumbnailDirectory);
            if (QFileInfo::exists(path))
                files.append(QJsonObject{{"path", path}, {"hidden", path + suffix}, {"original", path == original}});
        }
    }
    const auto journal = QDir(m_directory).filePath("staging/delete-" + QString::number(id) + ".json");
    writeJournal(journal, {{"id", QString::number(id)}, {"files", files}});
    try {
        LibrarySql::Transaction transaction(m_database);
        for (const auto &entry : files) {
            const auto file = entry.toObject();
            if (!QFile::rename(file.value("path").toString(), file.value("hidden").toString()))
                fail(QStringLiteral("文件正在使用，无法删除"));
        }
        query(m_database, "DELETE FROM posts WHERE id=?", {id});
        if (lastReference)
            query(m_database, "DELETE FROM files WHERE id=?", {fileId});
        transaction.commit();
    } catch (...) {
        recoverFileOperations();
        throw;
    }
    try {
        recoverFileOperations();
    } catch (const std::exception &e) {
        return QString::fromUtf8(e.what());
    }
    return {};
}

QString LibraryStore::migrateStorage(bool originals, const QString &destination,
                                     const std::function<void(qint64, qint64)> &progress)
{
    recoverFileOperations();
    const auto source = clean(originals ? m_mediaDirectory : m_thumbnailDirectory);
    const auto target = clean(destination);
    if (source.compare(target, Qt::CaseInsensitive) == 0)
        return {};
    const auto other = originals ? m_thumbnailDirectory : m_mediaDirectory;
    const auto transfers = QDir(m_directory).filePath("transfers");
    if (inside(target, source) || inside(source, target) ||
        target.compare(clean(m_directory), Qt::CaseInsensitive) == 0 || inside(m_directory, target) ||
        inside(target, other) || inside(other, target) || target.compare(clean(other), Qt::CaseInsensitive) == 0 ||
        inside(target, QDir(m_directory).filePath("staging")) || inside(target, transfers)
        || target.compare(clean(transfers), Qt::CaseInsensitive) == 0)
        fail(QStringLiteral("请选择独立的空目录"));
    for (QFileInfo part(target); !part.isRoot(); part.setFile(part.absolutePath()))
        if (part.isSymLink())
            fail(QStringLiteral("目标目录不能包含符号链接"));
    if (!QDir().mkpath(target) || !QDir(target).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty())
        fail(QStringLiteral("目标目录必须为空且可写"));
    struct Entry {
        QString relative;
        QByteArray hash;
    };
    QList<Entry> entries;
    auto rows = query(m_database, "SELECT relative_path,sha256 FROM files ORDER BY id");
    while (rows.next()) {
        const auto hash = rows.value(1).toByteArray();
        const auto hex = QString::fromLatin1(hash.toHex());
        const auto relative = originals ? rows.value(0).toString() : hex.left(2) + '/' + hex + ".png";
        const auto path = QDir(source).filePath(relative);
        safePath(path, source);
        if (!QFileInfo::exists(path) && !originals)
            continue; // Disposable cache may be missing.
        entries.append({relative, originals ? hash : digest(path)});
    }
    rows.finish();
    const auto journal = QDir(m_directory).filePath("staging/migration.json");
    QJsonArray manifest;
    for (const auto &entry : entries)
        manifest.append(QJsonObject{{"relative", entry.relative}, {"hash", QString::fromLatin1(entry.hash.toHex())}});
    writeJournal(journal, {{"source", source}, {"target", target}, {"originals", originals}, {"files", manifest}});
    QStringList copied;
    try {
        qint64 done = 0;
        progress(done, entries.size());
        for (const auto &entry : entries) {
            if (QThread::currentThread()->isInterruptionRequested())
                fail(QStringLiteral("迁移已取消"));
            const auto from = QDir(source).filePath(entry.relative), to = QDir(target).filePath(entry.relative);
            safePath(to, target);
            if (!QDir().mkpath(QFileInfo(to).absolutePath()))
                fail(QStringLiteral("无法创建目标目录"));
            QFile input(from);
            QSaveFile output(to);
            if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
                fail(QStringLiteral("无法复制文件：%1").arg(from));
            QCryptographicHash hash(QCryptographicHash::Sha256);
            while (!input.atEnd()) {
                if (QThread::currentThread()->isInterruptionRequested())
                    fail(QStringLiteral("迁移已取消"));
                const auto buffer = input.read(1024 * 1024);
                if (buffer.isEmpty() && input.error() != QFileDevice::NoError)
                    fail(QStringLiteral("读取文件失败"));
                if (output.write(buffer) != buffer.size())
                    fail(QStringLiteral("写入文件失败"));
                hash.addData(buffer);
            }
            if (hash.result() != entry.hash || !output.commit())
                fail(QStringLiteral("复制校验失败：%1").arg(from));
            copied.append(to);
            if (digest(to) != entry.hash)
                fail(QStringLiteral("目标文件校验失败"));
            progress(++done, entries.size());
        }
        // One atomic SQLite update is the switch point. Old originals stay intact until here.
        query(m_database,
              "INSERT INTO library_settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",
              {originals ? "media_root" : "thumbnail_root", target});
    } catch (...) {
        bool cleaned = true;
        for (const auto &path : copied)
            if (!QFile::remove(path))
                cleaned = false;
        for (const auto &entry : entries)
            QDir(target).rmdir(QFileInfo(entry.relative).path());
        if (cleaned)
            QFile::remove(journal);
        throw;
    }
    if (originals)
        m_mediaDirectory = target;
    else
        m_thumbnailDirectory = target;
    int remaining = 0;
    for (const auto &entry : entries) {
        const auto path = QDir(source).filePath(entry.relative);
        if (!QFile::remove(path))
            ++remaining;
        QDir(source).rmdir(QFileInfo(entry.relative).path());
    }
    if (!remaining)
        QFile::remove(journal);
    return remaining ? QStringLiteral("迁移已完成，旧目录有 %1 个文件未能清理").arg(remaining) : QString();
}

PostSelectionSnapshot LibraryStore::resolveSelection(const PostRanges &ranges, const CollectionQuery &filter)
{
    const auto condition = compileCollectionQuery(filter);
    PostSelectionSnapshot plan;
    QSet<qint64> seen;
    for (const auto &range : ranges) {
        if (range.first < 0 || range.second < range.first || range.second - range.first >= 1000)
            fail(QStringLiteral("选区无效"));
        auto values = condition.values;
        values << range.second - range.first + 1 << range.first;
        auto result = query(m_database,
                            "SELECT p.id,p.trashed_at FROM posts p WHERE " + condition.where +
                                " ORDER BY " + collectionOrderBy(filter) + " LIMIT ? OFFSET ?",
                            values);
        while (result.next()) {
            const auto id = result.value(0).toLongLong();
            if (seen.contains(id))
                continue;
            seen.insert(id);
            if (seen.size() > 1000)
                fail(QStringLiteral("选区超过当前页范围"));
            (result.value(1).isNull() ? plan.active : plan.trashed).append(id);
        }
    }
    return plan;
}
