#include "librarystore.h"
#include "sqlhelpers.h"
#include <QCryptographicHash>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QThread>

using namespace LibrarySql;
namespace {
void checkTagRequest(const std::function<bool()> &current)
{
    if (QThread::currentThread()->isInterruptionRequested() || (current && !current()))
        fail(QStringLiteral("标签操作已取消或过期"));
}
TagRecord readTag(const QSqlQuery &row)
{
    return {row.value(0).toLongLong(), row.value(1).toLongLong(), row.value(2).toString(), row.value(3).toString()};
}
}

TagPage LibraryStore::tagPage(const TagDirectoryQuery &filter, const std::function<bool()> &current)
{
    checkTagRequest(current);
    if (filter.page < 1 || filter.namespaceId < -1 || filter.text.size() > 4096)
        fail(QStringLiteral("标签目录条件无效"));
    TagPage result;
    result.namespaces = m_tagNamespaces;
    if (result.namespaces.isEmpty()) {
        auto groups = query(m_database, "SELECT n.id,n.name,COUNT(t.id) FROM tag_namespaces n "
            "LEFT JOIN tags t ON t.namespace_id=n.id GROUP BY n.id HAVING n.id=0 OR COUNT(t.id)>0 "
            "ORDER BY (n.id<>0),n.name COLLATE NOCASE,n.id");
        int dictionaryCount = 0;
        while (groups.next()) {
            dictionaryCount += groups.value(2).toInt();
            result.namespaces.append(QVariantMap{{"id", groups.value(0)}, {"name", groups.value(1)}, {"count", groups.value(2)}});
        }
        result.namespaces.prepend(QVariantMap{{"id", -1}, {"name", QStringLiteral("全部")}, {"count", dictionaryCount}});
        checkTagRequest(current);
        m_tagNamespaces = result.namespaces;
    }
    const auto fullName = QStringLiteral("CASE WHEN n.id=0 THEN t.name ELSE n.name||':'||t.name END");
    QString from = " FROM tags t JOIN tag_namespaces n ON n.id=t.namespace_id ";
    const auto dictionaryFrom = from;
    const bool sortByCount = filter.order == "files";
    if (sortByCount)
        from += "LEFT JOIN (SELECT pt.tag_id,COUNT(*) AS normal_count FROM post_tags pt "
                "JOIN posts p ON p.id=pt.post_id WHERE p.trashed_at IS NULL GROUP BY pt.tag_id) counts ON counts.tag_id=t.id ";
    QString where = " WHERE 1";
    QVariantList values;
    if (filter.namespaceId >= 0) { where += " AND t.namespace_id=?"; values << filter.namespaceId; }
    if (filter.unusedOnly) where += " AND NOT EXISTS(SELECT 1 FROM post_tags pt WHERE pt.tag_id=t.id)";
    const QString order = sortByCount ? QStringLiteral("COALESCE(counts.normal_count,0) DESC,t.id")
        : filter.order == "name" ? fullName + " COLLATE NOCASE,t.id" : QStringLiteral("t.id");
    const QString columns = "t.id,t.namespace_id,n.name,t.name";
    const auto text = filter.text.trimmed();
    if (text.isEmpty() && !(sortByCount && filter.preferredId > 0)) {
        auto count = query(m_database, "SELECT COUNT(*)" + dictionaryFrom + where, values);
        count.next(); result.total = count.value(0).toInt(); count.finish();
        result.page = qBound(1, filter.page, qMax(1, (result.total + TagPage::Size - 1) / TagPage::Size));
        if (filter.preferredId > 0) {
            auto args = values; args << filter.preferredId;
            auto position = query(m_database, "SELECT row FROM (SELECT t.id,ROW_NUMBER() OVER(ORDER BY " + order
                + ")-1 AS row" + from + where + ") WHERE id=?", args);
            if (position.next()) result.page = position.value(0).toInt() / TagPage::Size + 1;
        }
        auto args = values; args << (result.page - 1) * TagPage::Size;
        auto rows = query(m_database, "SELECT " + columns + from + where + " ORDER BY " + order + " LIMIT 100 OFFSET ?", args);
        while (rows.next()) { checkTagRequest(current); result.records.append(readTag(rows)); }
    } else {
        // Reuse one ordered stream for Unicode search or preferred count-sort position.
        // Retain only bounded page buffers, including the requested and preferred pages.
        auto rows = query(m_database, "SELECT " + columns + from + where + " ORDER BY " + order, values);
        QList<TagRecord> block, requested, preferred, last;
        int blockPage = 1, preferredPage = 0;
        bool containsPreferred = false;
        const auto flush = [&] {
            if (blockPage == filter.page) requested = block;
            if (containsPreferred) { preferred = block; preferredPage = blockPage; }
            last = block; block.clear(); containsPreferred = false; ++blockPage;
        };
        while (rows.next()) {
            checkTagRequest(current);
            const auto record = readTag(rows);
            if (!record.fullName().contains(text, Qt::CaseInsensitive)) continue;
            block.append(record); ++result.total;
            containsPreferred = containsPreferred || record.id == filter.preferredId;
            if (block.size() == TagPage::Size) flush();
        }
        if (!block.isEmpty()) flush();
        result.page = preferredPage ? preferredPage : qBound(1, filter.page, qMax(1, (result.total + 99) / 100));
        result.records = preferredPage ? preferred : requested.isEmpty() ? last : requested;
    }
    checkTagRequest(current);
    if (!result.records.isEmpty()) {
        QJsonArray ids;
        for (const auto &record : result.records) ids.append(record.id);
        auto counts = query(m_database, "SELECT pt.tag_id,SUM(p.trashed_at IS NULL),SUM(p.trashed_at IS NOT NULL) "
            "FROM post_tags pt JOIN posts p ON p.id=pt.post_id WHERE pt.tag_id IN (SELECT value FROM json_each(?)) GROUP BY pt.tag_id",
            {QString::fromUtf8(QJsonDocument(ids).toJson(QJsonDocument::Compact))});
        QHash<qint64, QPair<int,int>> totals;
        while (counts.next()) totals.insert(counts.value(0).toLongLong(), {counts.value(1).toInt(), counts.value(2).toInt()});
        for (auto &record : result.records) { const auto counts = totals.value(record.id); record.fileCount = counts.first; record.trashCount = counts.second; }
    }
    checkTagRequest(current);
    return result;
}

TagSnapshot LibraryStore::tagSnapshot(qint64 id, const std::function<bool()> &current, bool withBaseline)
{
    checkTagRequest(current);
    TagSnapshot snapshot;
    auto target = query(m_database, "SELECT t.id,t.namespace_id,n.name,t.name FROM tags t "
        "JOIN tag_namespaces n ON n.id=t.namespace_id WHERE t.id=?", {id});
    if (!target.next()) fail(QStringLiteral("标签不存在，请刷新目录"));
    snapshot.tag = readTag(target); target.finish();
    if (!withBaseline) {
        auto counts = query(m_database, "SELECT SUM(p.trashed_at IS NULL),SUM(p.trashed_at IS NOT NULL),"
            "(SELECT COUNT(*) FROM artist_work_tags WHERE tag_id=?) FROM post_tags pt "
            "JOIN posts p ON p.id=pt.post_id WHERE pt.tag_id=?", {id, id});
        counts.next(); snapshot.tag.fileCount = counts.value(0).toInt(); snapshot.tag.trashCount = counts.value(1).toInt();
        snapshot.artistCount = counts.value(2).toInt();
        checkTagRequest(current);
        return snapshot;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto add = [&hash](const QString &value) {
        const auto bytes = value.toUtf8(); hash.addData(QByteArray::number(bytes.size())); hash.addData(":"); hash.addData(bytes);
    };
    add(QString::number(id)); add(snapshot.tag.nameSpace); add(snapshot.tag.name);
    auto posts = query(m_database, "SELECT p.id,p.trashed_at FROM post_tags pt JOIN posts p ON p.id=pt.post_id "
        "WHERE pt.tag_id=? ORDER BY p.id", {id});
    while (posts.next()) {
        checkTagRequest(current); add(QString::number(posts.value(0).toLongLong()));
        add(posts.value(1).isNull() ? QStringLiteral("normal") : posts.value(1).toString());
        if (posts.value(1).isNull()) ++snapshot.tag.fileCount; else ++snapshot.tag.trashCount;
    }
    add(QStringLiteral("artists"));
    auto artists = query(m_database, "SELECT artist_id,position FROM artist_work_tags WHERE tag_id=? ORDER BY artist_id", {id});
    while (artists.next()) { checkTagRequest(current); add(artists.value(0).toString()); add(artists.value(1).toString()); ++snapshot.artistCount; }
    snapshot.baseline = QString::fromLatin1(hash.result().toHex());
    return snapshot;
}

QString LibraryStore::renameTag(const TagSnapshot &snapshot, const QString &rawNamespace, const QString &rawName,
                             const std::function<bool()> &current)
{
    const auto ns = rawNamespace == snapshot.tag.nameSpace ? rawNamespace : rawNamespace.trimmed();
    const auto name = rawName == snapshot.tag.name ? rawName : rawName.trimmed();
    const auto invalidCharacters = [](const QString &value) { return value.contains(',') || value.contains(QChar(0xff0c)) || value.contains('\n') || value.contains('\r'); };
    if (name.isEmpty() || ns.size() + name.size() + (ns.isEmpty() ? 0 : 1) > 4096 || ns.contains(':')
        || invalidCharacters(ns) || (name != snapshot.tag.name && invalidCharacters(name))
        || (ns.isEmpty() && name.contains(':')))
        fail(QStringLiteral("标签名称无效；名称必填，完整标签不超过4096字符"));
    checkTagRequest(current);
    Transaction transaction(m_database);
    if (tagSnapshot(snapshot.tag.id, current).baseline != snapshot.baseline)
        fail(QStringLiteral("标签或关联已变化，请取消编辑后重新加载"));
    qint64 namespaceId = 0;
    if (!ns.isEmpty()) {
        query(m_database, "INSERT OR IGNORE INTO tag_namespaces(name) VALUES(?)", {ns});
        auto row = query(m_database, "SELECT id FROM tag_namespaces WHERE name=?", {ns}); row.next(); namespaceId = row.value(0).toLongLong();
    }
    auto conflict = query(m_database, "SELECT id FROM tags WHERE namespace_id=? AND name=? AND id<>?", {namespaceId, name, snapshot.tag.id});
    if (conflict.next()) fail(QStringLiteral("目标标签已存在，不能重命名为相同标签"));
    conflict.finish();
    query(m_database, "UPDATE tags SET namespace_id=?,name=? WHERE id=?", {namespaceId, name, snapshot.tag.id});
    m_tagNamespaces.clear();
    checkTagRequest(current); transaction.commit();
    return ns.isEmpty() ? name : ns + ':' + name;
}

void LibraryStore::deleteTag(const TagSnapshot &snapshot, const std::function<bool()> &current)
{
    checkTagRequest(current);
    Transaction transaction(m_database);
    if (tagSnapshot(snapshot.tag.id, current).baseline != snapshot.baseline)
        fail(QStringLiteral("标签或影响范围已变化，请重新确认删除"));
    query(m_database, "DELETE FROM tags WHERE id=?", {snapshot.tag.id});
    m_tagNamespaces.clear();
    checkTagRequest(current); transaction.commit();
}
