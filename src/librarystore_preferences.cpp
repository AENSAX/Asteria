#include "librarystore.h"
#include "sqlhelpers.h"

using namespace LibrarySql;

CollectionFilters LibraryStore::collectionFilters(QString *warning)
{
    if (warning) warning->clear();
    auto row = query(m_database, "SELECT value FROM library_settings WHERE key='post_filters'");
    if (!row.next()) return {};
    try {
        return parseCollectionFilters(row.value(0).toString().toUtf8());
    } catch (const std::exception &) {
        if (warning) *warning = QStringLiteral("浏览设置无效，已使用默认筛选和排序；收藏数据未修改");
        return {};
    }
}

void LibraryStore::saveCollectionFilters(const CollectionFilters &filters, const std::function<bool()> &current)
{
    const auto value = QString::fromUtf8(serializeCollectionFilters(filters));
    const auto checkCurrent = [&] {
        if (current && !current()) fail(QStringLiteral("筛选保存请求已过期"));
    };
    checkCurrent();
    Transaction transaction(m_database);
    query(m_database, "INSERT INTO library_settings(key,value) VALUES('post_filters',?) "
                      "ON CONFLICT(key) DO UPDATE SET value=excluded.value WHERE value<>excluded.value", {value});
    checkCurrent();
    transaction.commit();
}
