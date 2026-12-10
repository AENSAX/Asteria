#include "librarystore.h"
#include "sqlhelpers.h"
#include <QThread>
#include <limits>

using namespace LibrarySql;
void LibraryStore::movePost(qint64 id, qint64 target, bool after, const CollectionQuery &filter, const std::function<bool()> &current)
{
    const auto check = [&] {
        if (QThread::currentThread()->isInterruptionRequested() || (current && !current()))
            fail(QStringLiteral("排序已取消或查询已变化"));
    };
    check();
    if (filter.sortOrder != "manual") fail(QStringLiteral("当前不是手动排序"));
    if (id <= 0 || target <= 0) fail(QStringLiteral("排序目标无效"));
    if (id == target) return;
    Transaction transaction(m_database);
    const auto condition = compileCollectionQuery(filter);
    auto args = condition.values; args << id << target;
    auto matches = query(m_database, "SELECT COUNT(*) FROM posts p WHERE (" + condition.where + ") AND p.id IN (?,?)", args);
    matches.next();
    if (matches.value(0).toInt() != 2) fail(QStringLiteral("排序文件已不在当前结果中"));
    matches.finish();
    qint64 key = 0;
    bool found = false;
    for (int attempt = 0; attempt < 2 && !found; ++attempt) {
        auto row = query(m_database, "SELECT sort_order FROM posts WHERE id=?", {target}); row.next();
        const auto targetKey = row.value(0).toLongLong(); row.finish();
        auto neighbor = query(m_database, after
            ? "SELECT MAX(sort_order) FROM posts WHERE sort_order<? AND id<>?"
            : "SELECT MIN(sort_order) FROM posts WHERE sort_order>? AND id<>?", {targetKey, id});
        neighbor.next();
        if (neighbor.value(0).isNull()) {
            if (after && targetKey > 1) { key = targetKey / 2; found = true; }
            if (!after && targetKey < std::numeric_limits<qint64>::max() - 1024) { key = targetKey + 1024; found = true; }
        } else {
            const auto otherKey = neighbor.value(0).toLongLong();
            const auto low = qMin(targetKey, otherKey), high = qMax(targetKey, otherKey);
            if (high - low > 1) { key = low + (high - low) / 2; found = true; }
        }
        neighbor.finish();
        if (!found) {
            // Only exhausted integer gaps require a whole-library rebalance; order is preserved.
            check();
            query(m_database, "WITH positions AS MATERIALIZED (SELECT id,ROW_NUMBER() OVER(ORDER BY sort_order,id)*1024 AS key FROM posts) "
                "UPDATE posts SET sort_order=(SELECT key FROM positions WHERE positions.id=posts.id)");
        }
    }
    if (!found) fail(QStringLiteral("无法分配排序位置"));
    query(m_database, "UPDATE posts SET sort_order=? WHERE id=?", {key, id});
    check(); transaction.commit();
}
