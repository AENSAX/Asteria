#include "librarystore.h"
#include "sqlhelpers.h"

#include <QThread>
#include <algorithm>

using namespace LibrarySql;

PostEditBatch LibraryStore::editBatch(const PostRanges &ranges, const CollectionQuery &filter)
{
    // The selection resolver freezes IDs, including recycle-bin entries.
    const auto selection = resolveSelection(ranges, filter);
    PostEditBatch batch;
    batch.ids = selection.active + selection.trashed;
    std::sort(batch.ids.begin(), batch.ids.end(), std::greater<qint64>());
    if (batch.ids.isEmpty())
        fail(QStringLiteral("未选中文件"));
    QStringList placeholders;
    QVariantList ids;
    for (const auto id : batch.ids) {
        placeholders.append("?");
        ids.append(id);
    }
    const auto in = " IN (" + placeholders.join(',') + ")";
    auto rows = query(m_database,
                      "SELECT DISTINCT n.name,t.name FROM post_tags pt JOIN tags t ON t.id=pt.tag_id "
                      "JOIN tag_namespaces n ON n.id=t.namespace_id WHERE pt.post_id" +
                          in,
                      ids);
    while (rows.next()) {
        if (QThread::currentThread()->isInterruptionRequested())
            fail(QStringLiteral("编辑已取消"));
        const auto ns = rows.value(0).toString(), value = rows.value(1).toString();
        batch.tags.append(ns.isEmpty() ? value : ns + ':' + value);
    }
    rows = query(m_database, "SELECT DISTINCT value FROM post_sources WHERE post_id" + in, ids);
    while (rows.next()) {
        if (QThread::currentThread()->isInterruptionRequested())
            fail(QStringLiteral("编辑已取消"));
        batch.sources.append(rows.value(0).toString());
    }
    batch.tags.sort();
    batch.sources.sort();
    return batch;
}

void LibraryStore::saveBatch(const QList<qint64> &ids, const PostMetadataPatch &patch)
{
    if (ids.isEmpty() || ids.size() > 1000)
        fail(QStringLiteral("选区无效"));
    if (!patch.rating.isEmpty() && !ContentRating::isValid(patch.rating))
        fail(QStringLiteral("分级无效"));
    Transaction transaction(m_database);
    QList<qint64> addedTags;
    for (const auto &tag : patch.addedTags)
        addedTags.append(ensureTag(tag));
    QList<qint64> removedTags;
    for (const auto &tag : patch.removedTags) {
        auto rows = query(m_database,
                          "SELECT t.id FROM tags t JOIN tag_namespaces n ON n.id=t.namespace_id "
                          "WHERE CASE WHEN n.name='' THEN t.name ELSE n.name||':'||t.name END=?",
                          {tag});
        while (rows.next())
            removedTags.append(rows.value(0).toLongLong());
    }
    for (const auto id : ids) {
        if (QThread::currentThread()->isInterruptionRequested())
            fail(QStringLiteral("保存已取消"));
        auto exists = query(m_database, "SELECT 1 FROM posts WHERE id=?", {id});
        if (!exists.next())
            fail(QStringLiteral("文件 %1 已不存在").arg(id));
        exists.finish();
        if (!patch.rating.isEmpty())
            query(m_database, "UPDATE posts SET rating=? WHERE id=?", {patch.rating, id});
        for (const auto tag : removedTags)
            query(m_database, "DELETE FROM post_tags WHERE post_id=? AND tag_id=?", {id, tag});
        for (const auto tag : addedTags)
            query(m_database, "INSERT OR IGNORE INTO post_tags(post_id,tag_id) VALUES(?,?)", {id, tag});
        for (const auto &source : patch.removedSources)
            query(m_database, "DELETE FROM post_sources WHERE post_id=? AND value=?", {id, source});
        if (patch.addedSources.isEmpty())
            continue;
        auto position =
            query(m_database, "SELECT COALESCE(MAX(position),-1)+1 FROM post_sources WHERE post_id=?", {id});
        position.next();
        int next = position.value(0).toInt();
        position.finish();
        for (const auto &raw : patch.addedSources) {
            const auto source = raw.trimmed();
            if (source.isEmpty())
                continue;
            query(m_database, R"sql(
                INSERT INTO post_sources(post_id,position,value)
                SELECT ?,?,? WHERE NOT EXISTS(SELECT 1 FROM post_sources WHERE post_id=? AND value=?)
            )sql",
                  {id, next++, source, id, source});
        }
    }
    transaction.commit();
}
