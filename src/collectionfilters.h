#pragma once
#include "librarytypes.h"
#include <QByteArray>
#include <array>

// Value-only browsing policy. No SQL, filesystem, threads or controller state.
struct CollectionFilters {
    bool includeTrash = false;
    bool includeActive = true;
    bool includeTagged = true;
    bool includeUntagged = true;
    bool includeSourced = true;
    bool includeUnsourced = true;
    bool includeRated = true;
    bool includeUnrated = true;
    QStringList ratings = ContentRating::grades();
    QString sortOrder = QStringLiteral("manual");
    int randomSeed = 1;
    bool operator==(const CollectionFilters &) const = default;
};
Q_DECLARE_METATYPE(CollectionFilters)

struct CollectionVisibilityOption {
    const char *key;
    const char *setting;
    const char *label;
    bool CollectionFilters::*member;
};
const std::array<CollectionVisibilityOption, 8> &collectionVisibilityOptions();
bool isCollectionSortOrder(const QString &value);
bool matchesCollectionFilters(const PostDetails &post, const CollectionFilters &filters);
CollectionFilters parseCollectionFilters(const QByteArray &data);
QByteArray serializeCollectionFilters(const CollectionFilters &filters);
