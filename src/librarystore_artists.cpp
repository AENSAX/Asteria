#include "librarystore.h"
#include "artistmetadata.h"
#include "sqlhelpers.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QThread>

using namespace LibrarySql;

ArtistPage LibraryStore::artistPage(const QString &search, int offset, qint64 preferredId,
                                    const std::function<bool()> &current)
{
    if (offset < 0)
        fail(QStringLiteral("画师分页无效"));
    const auto check = [&] {
        if (QThread::currentThread()->isInterruptionRequested() || (current && !current()))
            fail(QStringLiteral("画师查找已取消"));
    };
    check();
    ArtistPage page;
    const auto text = search.trimmed();
    if (text.isEmpty()) {
        auto count = query(m_database, "SELECT COUNT(*) FROM artists");
        count.next();
        page.total = count.value(0).toInt();
        count.finish();
        auto rows = query(m_database, "SELECT id,name FROM artists ORDER BY name COLLATE NOCASE,id LIMIT 50 OFFSET ?",
                          {offset});
        while (rows.next())
            page.records.append({rows.value(0).toLongLong(), rows.value(1).toString(), 0});
        if (offset == 0 && preferredId > 0) {
            auto selected = query(m_database, "SELECT id,name FROM artists WHERE id=?", {preferredId});
            if (selected.next()) {
                page.preferred = {preferredId, selected.value(1).toString(), 0};
                auto position = query(
                    m_database,
                    "SELECT COUNT(*) FROM artists WHERE name<? COLLATE NOCASE OR (name=? COLLATE NOCASE AND id<?)",
                    {page.preferred.name, page.preferred.name, preferredId});
                position.next();
                page.preferredRow = position.value(0).toInt();
            }
        }
    } else {
        auto rows = query(m_database, R"sql(
            SELECT a.id,a.name,a.style_tags_json,(
                SELECT json_group_array(CASE WHEN n.name='' THEN t.name ELSE n.name||':'||t.name END)
                FROM artist_work_tags aw JOIN tags t ON t.id=aw.tag_id JOIN tag_namespaces n ON n.id=t.namespace_id
                WHERE aw.artist_id=a.id)
            FROM artists a ORDER BY a.name COLLATE NOCASE,a.id
        )sql");
        while (rows.next()) {
            check();
            const ArtistRecord record{rows.value(0).toLongLong(), rows.value(1).toString(), 0};
            bool matches = record.name.contains(text, Qt::CaseInsensitive);
            if (!matches) {
                // SQLite LOWER only folds ASCII; keep Unicode matching consistent with names and styles.
                const auto aliases = QJsonDocument::fromJson(rows.value(3).toByteArray()).array();
                for (const auto &alias : aliases)
                    if (alias.toString().contains(text, Qt::CaseInsensitive)) { matches = true; break; }
            }
            if (!matches) {
                const auto styles = ArtistMetadata::decodeStyles(rows.value(2).toString());
                for (const auto &style : styles)
                    if (style.contains(text, Qt::CaseInsensitive)) {
                        matches = true;
                        break;
                    }
            }
            if (!matches)
                continue;
            if (offset == 0 && record.id == preferredId) {
                page.preferredRow = page.total;
                page.preferred = record;
            }
            if (page.total >= offset && page.total < offset + 50)
                page.records.append(record);
            ++page.total;
        }
    }
    // Count only this batch (and an off-page selected item), never the whole catalogue.
    QSet<qint64> ids;
    for (const auto &record : page.records)
        ids.insert(record.id);
    if (page.preferred.id)
        ids.insert(page.preferred.id);
    if (!ids.isEmpty()) {
        QStringList placeholders;
        QVariantList values;
        for (const auto id : ids) {
            placeholders.append("?");
            values.append(id);
        }
        auto counts = query(m_database,
                            "SELECT aw.artist_id,COUNT(DISTINCT p.id) FROM artist_work_tags aw JOIN post_tags pt ON "
                            "pt.tag_id=aw.tag_id "
                            "JOIN posts p ON p.id=pt.post_id WHERE p.trashed_at IS NULL AND aw.artist_id IN (" +
                                placeholders.join(',') + ") GROUP BY aw.artist_id",
                            values);
        QHash<qint64, int> totals;
        while (counts.next())
            totals.insert(counts.value(0).toLongLong(), counts.value(1).toInt());
        for (auto &record : page.records)
            record.fileCount = totals.value(record.id);
        page.preferred.fileCount = totals.value(page.preferred.id);
    }
    check();
    return page;
}

ArtistProfile LibraryStore::artistProfile(qint64 id)
{
    auto row = query(m_database, R"sql(
        SELECT a.name,a.style_tags_json,a.homepages_json,a.note,
            (SELECT COUNT(DISTINCT p.id) FROM artist_work_tags aw JOIN post_tags pt ON pt.tag_id=aw.tag_id
             JOIN posts p ON p.id=pt.post_id WHERE aw.artist_id=a.id AND p.trashed_at IS NULL)
        FROM artists a WHERE a.id=?
    )sql",
                     {id});
    if (!row.next())
        fail(QStringLiteral("画师已不存在"));
    ArtistProfile profile;
    try {
        profile = ArtistMetadata::decode(row.value(1).toString(), row.value(2).toString(), row.value(3).toString());
    } catch (const std::exception &e) {
        fail(QStringLiteral("画师 %1：%2").arg(id).arg(QString::fromUtf8(e.what())));
    }
    profile.id = id;
    profile.name = row.value(0).toString();
    profile.fileCount = row.value(4).toInt();
    QJsonArray baseline{profile.name, row.value(1).toString(), row.value(2).toString(), row.value(3).toString()};
    auto tags = query(m_database, R"sql(
        SELECT t.id,n.name,t.name,
            (SELECT COUNT(*) FROM post_tags pt JOIN posts p ON p.id=pt.post_id WHERE pt.tag_id=t.id AND p.trashed_at IS NULL)
        FROM artist_work_tags aw JOIN tags t ON t.id=aw.tag_id JOIN tag_namespaces n ON n.id=t.namespace_id
        WHERE aw.artist_id=? ORDER BY aw.position
    )sql",
                      {id});
    while (tags.next()) {
        const auto tagId = tags.value(0).toLongLong();
        const auto ns = tags.value(1).toString(), value = tags.value(2).toString();
        const auto name = ns.isEmpty() ? value : ns + ':' + value;
        profile.workTags.append(QVariantMap{{"id", tagId}, {"name", name}, {"fileCount", tags.value(3).toInt()}});
        baseline.append(QJsonArray{QString::number(tagId), name});
    }
    profile.baseline = QString::fromUtf8(QJsonDocument(baseline).toJson(QJsonDocument::Compact));
    return profile;
}

ArtistProfile LibraryStore::saveArtist(qint64 id, const QString &baseline, const ArtistDraft &draft)
{
    const auto name = draft.name.trimmed();
    if (name.isEmpty() || name.size() > 256)
        fail(QStringLiteral("画师名称不能为空且不能超过 256 个字符"));
    if (draft.workTags.size() > 64)
        fail(QStringLiteral("作品标签不能超过 64 项"));
    const auto profile = ArtistMetadata::normalize(draft.styles, draft.homepages, draft.note);
    if (id < 0 || (id == 0 && !baseline.isEmpty()))
        fail(QStringLiteral("画师编辑目标无效"));
    if (QThread::currentThread()->isInterruptionRequested())
        fail(QStringLiteral("保存已取消"));
    Transaction transaction(m_database);
    qint64 target = id;
    QHash<QString, qint64> original;
    if (target > 0) {
        const auto current = artistProfile(id);
        if (current.baseline != baseline)
            fail(QStringLiteral("画师资料已发生变化，请取消编辑后重新加载"));
        for (const auto &value : current.workTags) {
            const auto tag = value.toMap();
            original.insert(tag.value("name").toString(), tag.value("id").toLongLong());
        }
        query(
            m_database, "UPDATE artists SET name=?,style_tags_json=?,homepages_json=?,note=? WHERE id=?",
            {name, ArtistMetadata::stylesJson(profile), ArtistMetadata::homepagesJson(profile), profile.note, target});
    } else {
        target =
            query(m_database, "INSERT INTO artists(name,style_tags_json,homepages_json,note) VALUES(?,?,?,?)",
                  {name, ArtistMetadata::stylesJson(profile), ArtistMetadata::homepagesJson(profile), profile.note})
                .lastInsertId()
                .toLongLong();
    }
    query(m_database, "DELETE FROM artist_work_tags WHERE artist_id=?", {target});
    QSet<qint64> seen;
    int position = 0;
    for (const auto &raw : draft.workTags) {
        if (raw.trimmed().isEmpty())
            continue;
        if (raw.size() > 4096)
            fail(QStringLiteral("作品标签不能超过 4096 个字符"));
        const auto tag = original.contains(raw) ? original.value(raw) : ensureTag(raw);
        if (seen.contains(tag))
            continue;
        seen.insert(tag);
        query(m_database, "INSERT INTO artist_work_tags(artist_id,tag_id,position) VALUES(?,?,?)",
              {target, tag, position++});
    }
    const auto saved = artistProfile(target);
    if (QThread::currentThread()->isInterruptionRequested())
        fail(QStringLiteral("保存已取消"));
    transaction.commit();
    return saved;
}

void LibraryStore::deleteArtist(qint64 id, const QString &baseline)
{
    Transaction transaction(m_database);
    if (artistProfile(id).baseline != baseline) fail(QStringLiteral("画师资料已变化，请重新加载后删除"));
    if (QThread::currentThread()->isInterruptionRequested()) fail(QStringLiteral("删除已取消"));
    query(m_database, "DELETE FROM artists WHERE id=?", {id});
    transaction.commit();
}
