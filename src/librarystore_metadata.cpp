#include "librarystore.h"
#include "sqlhelpers.h"
#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QSet>
#include <QThread>

using namespace LibrarySql;

PostDetails LibraryStore::post(qint64 postId)
{
    auto result = query(m_database, QStringLiteral(R"sql(
        SELECT p.id, p.original_name, f.relative_path, f.mime_type, f.width, f.height,
               f.size_bytes, p.imported_at, f.extension, p.rating, p.trashed_at, f.sha256, p.import_task_id
        FROM posts p JOIN files f ON f.id = p.file_id WHERE p.id = ?
    )sql"),
                        {postId});
    if (!result.next())
        fail(QStringLiteral("帖子不存在"));
    const QString path = originalPath(result.value(2).toString());
    if (!QFileInfo(path).isFile())
        fail(QStringLiteral("收藏库中的原文件已丢失：%1").arg(path));
    PostDetails details{result.value(0).toLongLong(),
                        result.value(1).toString(),
                        QUrl::fromLocalFile(path),
                        result.value(3).toString(),
                        QSize(result.value(4).toInt(), result.value(5).toInt()),
                        {}};
    details.sizeBytes = result.value(6).toLongLong();
    details.importedAt = result.value(7).toLongLong();
    details.importTaskId = result.value(12).toLongLong();
    details.extension = result.value(8).toString();
    details.rating = result.value(9).toString();
    details.trashed = !result.value(10).isNull();
    details.thumbnailUrl = QUrl::fromLocalFile(thumbnailPath(result.value(11).toByteArray()));
    auto tags = query(m_database, QStringLiteral(R"sql(
        SELECT n.name, t.name FROM tags t JOIN tag_namespaces n ON n.id = t.namespace_id
        JOIN post_tags pt ON pt.tag_id = t.id WHERE pt.post_id = ?
        ORDER BY (n.id = 0), n.name COLLATE NOCASE, n.id, t.name COLLATE NOCASE, t.id
    )sql"),
                      {postId});
    while (tags.next()) {
        const QString nameSpace = tags.value(0).toString();
        const QString value = tags.value(1).toString();
        if (details.tagGroups.isEmpty() || details.tagGroups.last().nameSpace != nameSpace)
            details.tagGroups.append(PostDetails::TagGroup{nameSpace, {}});
        details.tagGroups.last().values.append(value);
        details.tags.append(nameSpace.isEmpty() ? value : nameSpace + QLatin1Char(':') + value);
    }
    if (details.tagGroups.isEmpty() || !details.tagGroups.last().nameSpace.isEmpty())
        details.tagGroups.append(
            PostDetails::TagGroup{{}, {}}); // Keep a description heading even without unnamespaced tags.
    auto sources = query(
        m_database, QStringLiteral("SELECT value FROM post_sources WHERE post_id = ? ORDER BY position"), {postId});
    while (sources.next())
        details.sources.append(sources.value(0).toString());
    if (details.mimeType.startsWith(QStringLiteral("image/"))) {
        QImageReader reader(path);
        details.animated = reader.supportsAnimation() && reader.imageCount() != 1;
    }
    return details;
}

PostDetails LibraryStore::savePost(qint64 postId, const QStringList &tags, const QStringList &sources,
                                   const QString &rating, const std::function<bool()> &current)
{
    if (!ContentRating::isValid(rating))
        fail(QStringLiteral("分级无效"));
    Transaction transaction(m_database);
    auto exists = query(m_database, QStringLiteral("SELECT 1 FROM posts WHERE id = ?"), {postId});
    if (!exists.next())
        fail(QStringLiteral("帖子不存在"));
    exists.finish();
    query(m_database, QStringLiteral("UPDATE posts SET rating = ? WHERE id = ?"), {rating, postId});

    // Reuse dictionary IDs for unchanged tags instead of resolving them again.
    QHash<QString, qint64> existingTags;
    {
        auto oldTags = query(m_database, QStringLiteral(R"sql(
            SELECT t.id, n.name, t.name FROM post_tags pt
            JOIN tags t ON t.id = pt.tag_id JOIN tag_namespaces n ON n.id = t.namespace_id
            WHERE pt.post_id = ?
        )sql"),
                             {postId});
        while (oldTags.next()) {
            const QString nameSpace = oldTags.value(1).toString();
            const QString value = oldTags.value(2).toString();
            existingTags.insert(nameSpace.isEmpty() ? value : nameSpace + QLatin1Char(':') + value,
                                oldTags.value(0).toLongLong());
        }
    }
    QSet<qint64> tagIds;
    for (const auto &raw : tags) {
        if (existingTags.contains(raw)) {
            tagIds.insert(existingTags.value(raw));
            continue;
        }
        if (!raw.trimmed().isEmpty())
            tagIds.insert(ensureTag(raw));
    }
    query(m_database, QStringLiteral("DELETE FROM post_tags WHERE post_id = ?"), {postId});
    for (const auto id : tagIds)
        query(m_database, QStringLiteral("INSERT INTO post_tags(post_id, tag_id) VALUES (?, ?)"), {postId, id});
    query(m_database, QStringLiteral("DELETE FROM post_sources WHERE post_id = ?"), {postId});
    QSet<QString> seenSources;
    int position = 0;
    for (const auto &raw : sources) {
        const QString source = raw.trimmed();
        if (source.isEmpty() || seenSources.contains(source))
            continue;
        seenSources.insert(source);
        query(m_database, QStringLiteral("INSERT INTO post_sources(post_id, position, value) VALUES (?, ?, ?)"),
              {postId, position++, source});
    }
    const auto saved = post(postId);
    if (QThread::currentThread()->isInterruptionRequested() || (current && !current()))
        fail(QStringLiteral("保存已取消"));
    transaction.commit();
    return saved;
}

qint64 LibraryStore::ensureTag(const QString &raw)
{
    const QString fullName = raw.trimmed();
    if (fullName.isEmpty())
        fail(QStringLiteral("标签不能为空"));
    QString nameSpace;
    QString value = fullName;
    const int separator = fullName.indexOf(QLatin1Char(':'));
    if (separator >= 0) {
        nameSpace = fullName.left(separator).trimmed();
        value = fullName.mid(separator + 1).trimmed();
        if (nameSpace.isEmpty() || value.isEmpty())
            fail(QStringLiteral("标签“%1”的 namespace 和值不能为空").arg(fullName));
    }
    qint64 namespaceId = 0;
    if (!nameSpace.isEmpty()) {
        if (query(m_database, QStringLiteral("INSERT INTO tag_namespaces(name) VALUES (?) ON CONFLICT(name) DO NOTHING"),
                  {nameSpace}).numRowsAffected() > 0)
            m_tagNamespaces.clear();
        auto row = query(m_database, QStringLiteral("SELECT id FROM tag_namespaces WHERE name = ?"), {nameSpace});
        row.next();
        namespaceId = row.value(0).toLongLong();
    }
    const auto inserted = query(
        m_database,
        QStringLiteral("INSERT INTO tags(namespace_id, name) VALUES (?, ?) ON CONFLICT(namespace_id, name) DO NOTHING"),
        {namespaceId, value});
    if (inserted.numRowsAffected() > 0) m_tagNamespaces.clear();
    auto row = query(m_database, QStringLiteral("SELECT id FROM tags WHERE namespace_id = ? AND name = ?"),
                     {namespaceId, value});
    row.next();
    return row.value(0).toLongLong();
}
