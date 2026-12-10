#include "collectionquery.h"
#include <stdexcept>

namespace
{
[[noreturn]] void invalid(const QString &message)
{
    throw std::runtime_error(message.toUtf8().constData());
}
struct Token {
    QString text;
    bool literal = false;
};
class Parser
{
  public:
    explicit Parser(const QString &text)
    {
        if (text.size() > 4096)
            invalid(QStringLiteral("搜索内容过长"));
        for (int i = 0; i < text.size();) {
            if (text[i].isSpace()) {
                ++i;
                continue;
            }
            Token token;
            if (text[i] == '"') {
                token.literal = true;
                ++i;
                bool closed = false;
                while (i < text.size()) {
                    const auto ch = text[i++];
                    if (ch == '"') {
                        closed = true;
                        break;
                    }
                    if (ch == '\\' && i < text.size())
                        token.text += text[i++];
                    else
                        token.text += ch;
                }
                if (!closed)
                    invalid(QStringLiteral("搜索引号未闭合"));
            } else if (QStringLiteral("()&|!-").contains(text[i]))
                token.text = text[i++];
            else {
                while (i < text.size() && !text[i].isSpace() && !QStringLiteral("()&|!").contains(text[i]))
                    token.text += text[i++];
            }
            tokens.append(token);
            if (tokens.size() > 256)
                invalid(QStringLiteral("搜索条件过多"));
        }
    }
    QuerySql compile()
    {
        if (tokens.isEmpty())
            return {QStringLiteral("1"), {}};
        const auto expression = either(0);
        if (at != tokens.size())
            invalid(QStringLiteral("搜索表达式不完整"));
        return {expression, values};
    }

  private:
    bool is(const QString &kind) const
    {
        if (at >= tokens.size() || tokens[at].literal)
            return false;
        const auto t = tokens[at].text.toUpper();
        if (kind == "AND")
            return t == "AND" || t == "&" || t == QStringLiteral("与");
        if (kind == "OR")
            return t == "OR" || t == "|" || t == QStringLiteral("或");
        if (kind == "NOT")
            return t == "NOT" || t == "!" || t == "-" || t == QStringLiteral("非");
        return t == kind;
    }
    QString either(int depth)
    {
        auto result = both(depth + 1);
        while (is("OR")) {
            ++at;
            result = '(' + result + " OR " + both(depth + 1) + ')';
        }
        return result;
    }
    QString both(int depth)
    {
        auto result = unary(depth + 1);
        while (at < tokens.size() && !is("OR") && !is(")")) {
            if (is("AND"))
                ++at;
            result = '(' + result + " AND " + unary(depth + 1) + ')';
        }
        return result;
    }
    QString unary(int depth)
    {
        if (depth > 64 || at >= tokens.size())
            invalid(QStringLiteral("搜索表达式不完整或嵌套过深"));
        if (is("NOT")) {
            ++at;
            return "(NOT " + unary(depth + 1) + ')';
        }
        if (is("(")) {
            ++at;
            const auto result = either(depth + 1);
            if (!is(")"))
                invalid(QStringLiteral("搜索括号未闭合"));
            ++at;
            return '(' + result + ')';
        }
        if (is(")") || is("AND") || is("OR"))
            invalid(QStringLiteral("搜索运算符缺少标签"));
        const auto token = tokens[at++];
        const auto full = token.text;
        if (full.trimmed().isEmpty())
            invalid(QStringLiteral("搜索标签不能为空"));
        if (!token.literal && full.startsWith(QStringLiteral("import:"), Qt::CaseInsensitive)) {
            const auto number = full.mid(7);
            for (const auto ch : number)
                if (ch < '0' || ch > '9')
                    invalid(QStringLiteral("导入任务编号必须为正整数"));
            bool valid = false;
            const auto id = number.toLongLong(&valid);
            if (!valid || id <= 0)
                invalid(QStringLiteral("导入任务编号必须为正整数"));
            values << id;
            return QStringLiteral("p.import_task_id=?");
        }
        const int colon = full.indexOf(':');
        const auto ns = colon < 0 ? QStringLiteral("") : full.left(colon);
        const auto value = colon < 0 ? full : full.mid(colon + 1);
        if (value.isEmpty() || (colon >= 0 && ns.isEmpty()))
            invalid(QStringLiteral("搜索标签的 namespace 和值不能为空"));
        values << ns << value;
        return QStringLiteral("EXISTS (SELECT 1 FROM post_tags pt JOIN tags t ON t.id=pt.tag_id "
                              "JOIN tag_namespaces n ON n.id=t.namespace_id WHERE pt.post_id=p.id "
                              "AND n.name=? COLLATE NOCASE AND t.name=? COLLATE NOCASE)");
    }
    QList<Token> tokens;
    int at = 0;
    QVariantList values;
};
} // namespace

QuerySql compileCollectionQuery(const CollectionQuery &query)
{
    auto result = Parser(query.restrictTagIds ? query.refinement : query.text).compile();
    const auto idSet = [](const QList<qint64> &ids) {
        QStringList values;
        for (const auto id : ids) {
            if (id <= 0) invalid(QStringLiteral("文件或标签 ID 无效"));
            values.append(QString::number(id));
        }
        return '[' + values.join(',') + ']';
    };
    if (query.restrictTagIds) {
        result.where = '(' + result.where + ") AND p.id IN (SELECT scope.post_id FROM post_tags scope "
            "WHERE scope.tag_id IN (SELECT value FROM json_each(?)))";
        result.values << idSet(query.tagIds);
    }
    if (query.restrictPostIds) {
        result.where = '(' + result.where + ") AND p.id IN (SELECT value FROM json_each(?))";
        result.values << idSet(query.postIds);
    }
    const auto includePair = [&](bool present, bool absent, const QString &condition) {
        if (present && absent) return;
        result.where = '(' + result.where + ") AND " + (present ? condition : absent ? "NOT (" + condition + ')' : QStringLiteral("0"));
    };
    // For known tag IDs, keep the visibility index from displacing indexed candidate lookups.
    const auto trash = query.restrictTagIds ? "+p.trashed_at IS NOT NULL" : "p.trashed_at IS NOT NULL";
    if (!query.includeTrash && query.includeActive) {
        const auto active = query.restrictTagIds ? "+p.trashed_at IS NULL" : "p.trashed_at IS NULL";
        result.where = active + QStringLiteral(" AND (") + result.where + ')';
    } else includePair(query.includeTrash, query.includeActive, trash);
    includePair(query.includeTagged, query.includeUntagged,
        QStringLiteral("EXISTS (SELECT 1 FROM post_tags filtered_tags WHERE filtered_tags.post_id=p.id)"));
    includePair(query.includeSourced, query.includeUnsourced,
        QStringLiteral("EXISTS (SELECT 1 FROM post_sources filtered_sources WHERE filtered_sources.post_id=p.id)"));
    QStringList placeholders;
    QStringList ratings;
    for (const auto &rating : query.ratings) {
        if (!ContentRating::grades().contains(rating))
            invalid(QStringLiteral("分级筛选无效"));
        if (!ratings.contains(rating)) ratings.append(rating);
    }
    if (!query.includeRated) {
        result.where = '(' + result.where + ") AND " + (query.includeUnrated ? QStringLiteral("p.rating=?") : QStringLiteral("0"));
        if (query.includeUnrated) result.values << ContentRating::Unrated;
        return result;
    }
    if (ratings.size() == ContentRating::grades().size()) {
        if (!query.includeUnrated) {
            result.where = '(' + result.where + ") AND p.rating<>?";
            result.values << ContentRating::Unrated;
        }
        return result;
    }
    if (query.includeUnrated) result.values << ContentRating::Unrated;
    for (const auto &rating : ratings) {
        placeholders << "?";
        result.values << rating;
    }
    QStringList alternatives;
    if (query.includeUnrated) alternatives << QStringLiteral("p.rating=?");
    if (!placeholders.isEmpty()) alternatives << "p.rating IN (" + placeholders.join(',') + ')';
    result.where = '(' + result.where + ") AND (" + (alternatives.isEmpty() ? QStringLiteral("0") : alternatives.join(" OR ")) + ')';
    return result;
}

QString quoteCollectionTag(const QString &tag)
{
    auto value=tag;
    value.replace('\\',QStringLiteral("\\\\"));
    value.replace('"',QStringLiteral("\\\""));
    return '"'+value+'"';
}

QString collectionOrderKey(const CollectionQuery &query)
{
    if (query.sortOrder == "manual") return QStringLiteral("p.sort_order");
    if (query.sortOrder == "imported") return QStringLiteral("p.imported_at");
    if (query.sortOrder == "tag-count")
        return QStringLiteral("(SELECT COUNT(*) FROM post_tags counted_tags WHERE counted_tags.post_id=p.id)");
    if (query.sortOrder != "random" || query.randomSeed < 1)
        invalid(QStringLiteral("文件排序条件无效"));
    // A seeded 31-bit permutation: deterministic across queries, pages and restarts.
    // Mask before multiplying so every SQLite intermediate stays within signed int64.
    QString key = QStringLiteral("((((p.id & 2147483647) + %1) * 1103515245) & 2147483647)").arg(query.randomSeed);
    const auto mix = [](const QString &value, int shift) {
        return QStringLiteral("((%1 | (%1 >> %2)) - (%1 & (%1 >> %2)))").arg(value).arg(shift);
    };
    key = QStringLiteral("((%1 * 12345) & 2147483647)").arg(mix(key,16));
    return mix(key,13);
}

QString collectionOrderBy(const CollectionQuery &query)
{
    return collectionOrderKey(query) + QStringLiteral(" DESC,p.id DESC");
}
