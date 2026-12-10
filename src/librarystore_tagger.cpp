#include "librarystore.h"
#include "sqlhelpers.h"
#include <QCryptographicHash>
#include <QHash>
#include <QSet>
#include <QThread>
#include <algorithm>

using namespace LibrarySql;
namespace {
void check(const TaggerCancellation &cancel)
{
    if (!cancel || cancel->load() || QThread::currentThread()->isInterruptionRequested())
        fail(QStringLiteral("生成任务已取消"));
}
void addTag(QCryptographicHash &hash, const QString &nameSpace, const QString &name)
{
    for (const auto &value : {nameSpace, name}) {
        const auto bytes = value.toUtf8();
        hash.addData(QByteArray::number(bytes.size()));
        hash.addData(":");
        hash.addData(bytes);
    }
}
QByteArray tagRevision(const QSqlDatabase &db, qint64 id, const TaggerCancellation &cancel)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    auto rows = query(db, "SELECT n.name,t.name FROM post_tags pt JOIN tags t ON t.id=pt.tag_id "
        "JOIN tag_namespaces n ON n.id=t.namespace_id WHERE pt.post_id=? ORDER BY n.name,t.name", {id});
    while (rows.next()) {
        check(cancel);
        addTag(hash, rows.value(0).toString(), rows.value(1).toString());
    }
    return hash.result();
}
}
TaggerPlan LibraryStore::taggerPlan(const PostRanges &ranges, const CollectionQuery &filter,
                                  const TaggerCancellation &cancel, bool ratingOnly)
{
    check(cancel);
    const auto selected = resolveSelection(ranges, filter);
    auto ids = selected.active + selected.trashed;
    if (ids.isEmpty() || ids.size() > 1000) fail(QStringLiteral("请选择1至1000个文件"));
    std::sort(ids.begin(), ids.end(), std::greater<qint64>());
    QStringList placeholders;
    QVariantList args;
    for (auto id : ids) { placeholders.append("?"); args.append(id); }
    const auto in = " IN (" + placeholders.join(',') + ")";
    auto rows = query(m_database, "SELECT p.id,p.original_name,f.relative_path,f.mime_type,p.rating FROM posts p "
        "JOIN files f ON f.id=p.file_id WHERE p.id" + in + " ORDER BY p.id DESC", args);
    TaggerPlan plan;
    QHash<qint64, int> positions;
    const auto emptyRevision = ratingOnly ? QByteArray{} : QCryptographicHash::hash(QByteArray{}, QCryptographicHash::Sha256);
    while (rows.next()) {
        check(cancel);
        if (!rows.value(3).toString().startsWith("image/")) { ++plan.skipped; continue; }
        const auto id = rows.value(0).toLongLong();
        if (!ratingOnly) positions.insert(id, int(plan.files.size()));
        plan.files.append({id, originalPath(rows.value(2).toString()), rows.value(1).toString(), emptyRevision, rows.value(4).toString()});
    }
    if (ratingOnly) return plan;
    // One ordered stream; retain a fixed-size revision per file instead of every original tag.
    rows = query(m_database, "SELECT pt.post_id,n.name,t.name FROM post_tags pt JOIN tags t ON t.id=pt.tag_id "
        "JOIN tag_namespaces n ON n.id=t.namespace_id WHERE pt.post_id" + in + " ORDER BY pt.post_id,n.name,t.name", args);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    int active = -1;
    while (rows.next()) {
        check(cancel);
        const auto found = positions.constFind(rows.value(0).toLongLong());
        if (found == positions.cend()) continue;
        if (active != *found) {
            if (active >= 0) plan.files[active].tagRevision = hash.result();
            hash.reset();
            active = *found;
        }
        addTag(hash, rows.value(1).toString(), rows.value(2).toString());
    }
    if (active >= 0) plan.files[active].tagRevision = hash.result();
    return plan;
}
void LibraryStore::applyGeneratedTags(const TaggerTarget &target, const QStringList &tags, bool overwrite,
                                      const TaggerCancellation &cancel)
{
    check(cancel);
    if (tags.isEmpty() || tags.size() > 1000) fail(QStringLiteral("模型标签为空或数量过多，文件未修改"));
    Transaction transaction(m_database);
    auto exists = query(m_database, "SELECT f.relative_path,f.mime_type FROM posts p JOIN files f ON f.id=p.file_id WHERE p.id=?", {target.id});
    if (!exists.next() || !exists.value(1).toString().startsWith("image/") || originalPath(exists.value(0).toString()) != target.path)
        fail(QStringLiteral("文件已变化，请重新选择"));
    exists.finish();
    if (tagRevision(m_database, target.id, cancel) != target.tagRevision)
        fail(QStringLiteral("标签已变化，生成结果未写入，请重试"));
    QSet<qint64> ids;
    for (const auto &tag : tags) {
        check(cancel);
        if (tag.isEmpty() || tag.size() > 4096 || tag.contains(',') || tag.contains(QChar(0xff0c))
            || tag.contains('\n') || tag.contains('\r') || tag.contains(QChar::Null))
            fail(QStringLiteral("模型标签格式无效"));
        ids.insert(ensureTag(tag));
    }
    if (overwrite) query(m_database, "DELETE FROM post_tags WHERE post_id=?", {target.id});
    for (auto id : ids) query(m_database, "INSERT OR IGNORE INTO post_tags(post_id,tag_id) VALUES(?,?)", {target.id, id});
    check(cancel);
    transaction.commit();
}
void LibraryStore::applyGeneratedRating(const TaggerTarget &target, const QString &rating,
                                       const TaggerCancellation &cancel)
{
    check(cancel);
    if (!ContentRating::grades().contains(rating)) fail(QStringLiteral("模型分级无效，文件未修改"));
    Transaction transaction(m_database);
    auto row = query(m_database, "SELECT f.relative_path,f.mime_type,p.rating FROM posts p JOIN files f ON f.id=p.file_id WHERE p.id=?", {target.id});
    if (!row.next() || !row.value(1).toString().startsWith("image/") || originalPath(row.value(0).toString()) != target.path)
        fail(QStringLiteral("文件已变化，请重新选择"));
    if (row.value(2).toString() != target.rating)
        fail(QStringLiteral("分级已变化，生成结果未写入，请重试"));
    row.finish();
    query(m_database, "UPDATE posts SET rating=? WHERE id=?", {rating, target.id});
    check(cancel);
    transaction.commit();
}
