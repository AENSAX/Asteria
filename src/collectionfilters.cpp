#include "collectionfilters.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <limits>
#include <stdexcept>

namespace {
[[noreturn]] void invalid() { throw std::runtime_error("浏览设置格式无效"); }
}

const std::array<CollectionVisibilityOption, 8> &collectionVisibilityOptions()
{
    static const std::array<CollectionVisibilityOption, 8> options{{
        {"tagged","includeTagged",QT_TRANSLATE_NOOP("LibraryController","有标签"),&CollectionFilters::includeTagged},
        {"untagged","includeUntagged",QT_TRANSLATE_NOOP("LibraryController","无标签"),&CollectionFilters::includeUntagged},
        {"rated","includeRated",QT_TRANSLATE_NOOP("LibraryController","有分级"),&CollectionFilters::includeRated},
        {"unrated","includeUnrated",QT_TRANSLATE_NOOP("LibraryController","无分级"),&CollectionFilters::includeUnrated},
        {"sourced","includeSourced",QT_TRANSLATE_NOOP("LibraryController","有来源"),&CollectionFilters::includeSourced},
        {"unsourced","includeUnsourced",QT_TRANSLATE_NOOP("LibraryController","无来源"),&CollectionFilters::includeUnsourced},
        {"trash","includeTrash",QT_TRANSLATE_NOOP("LibraryController","在回收站"),&CollectionFilters::includeTrash},
        {"active","includeActive",QT_TRANSLATE_NOOP("LibraryController","不在回收站"),&CollectionFilters::includeActive}
    }};
    return options;
}

bool isCollectionSortOrder(const QString &value)
{
    static const QStringList orders{"manual", "imported", "tag-count", "random"};
    return orders.contains(value);
}

bool matchesCollectionFilters(const PostDetails &post, const CollectionFilters &filters)
{
    return (post.trashed ? filters.includeTrash : filters.includeActive)
        && (post.tags.isEmpty() ? filters.includeUntagged : filters.includeTagged)
        && (post.sources.isEmpty() ? filters.includeUnsourced : filters.includeSourced)
        && ContentRating::visible(post.rating, filters.includeRated, filters.includeUnrated, filters.ratings);
}

CollectionFilters parseCollectionFilters(const QByteArray &data)
{
    if (data.size() > 65536) invalid();
    const auto document = QJsonDocument::fromJson(data);
    const auto object = document.object();
    if (!document.isObject() || object.value("version").toDouble(-1) != 2) invalid();
    CollectionFilters filters;
    for (const auto &option : collectionVisibilityOptions()) {
        const auto value = object.value(QString::fromLatin1(option.setting));
        if (!value.isBool()) invalid();
        filters.*(option.member) = value.toBool();
    }
    const auto ratings = object.value("ratings"), sort = object.value("sortOrder"), seed = object.value("randomSeed");
    if (!ratings.isArray() || ratings.toArray().size() > ContentRating::grades().size()
        || !sort.isString() || !isCollectionSortOrder(sort.toString()) || !seed.isDouble()) invalid();
    const auto number = seed.toDouble();
    if (number < 1 || number > std::numeric_limits<int>::max() || number != int(number)) invalid();
    filters.sortOrder = sort.toString();
    filters.randomSeed = int(number);
    filters.ratings.clear();
    for (const auto &value : ratings.toArray()) {
        if (!value.isString() || !ContentRating::grades().contains(value.toString()) || filters.ratings.contains(value.toString())) invalid();
        filters.ratings.append(value.toString());
    }
    filters.ratings = ContentRating::ordered(filters.ratings);
    return filters;
}

QByteArray serializeCollectionFilters(const CollectionFilters &filters)
{
    const auto ratings = ContentRating::ordered(filters.ratings);
    if (ratings.size() != filters.ratings.size() || !isCollectionSortOrder(filters.sortOrder) || filters.randomSeed < 1) invalid();
    QJsonObject object{{"version",2},{"ratings",QJsonArray::fromStringList(ratings)},
        {"sortOrder",filters.sortOrder},{"randomSeed",filters.randomSeed}};
    for (const auto &option : collectionVisibilityOptions())
        object.insert(QString::fromLatin1(option.setting), filters.*(option.member));
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}
