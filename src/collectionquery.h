#pragma once
#include "collectionfilters.h"
#include <QVariant>

struct CollectionQuery : CollectionFilters {
    QString text;
    QString label;
    QString refinement; // Additional expression within an explicit tag-ID scope.
    bool restrictTagIds = false;
    QStringList tagNames; // Display names parallel to the stable ID scope.
    QList<qint64> tagIds; // Union of explicit tag identities, additionally narrowed by text.
    QList<qint64> postIds;
    bool restrictPostIds = false;
};
struct QuerySql {
    QString where;
    QVariantList values;
};
QString quoteCollectionTag(const QString &tag);
QuerySql compileCollectionQuery(const CollectionQuery &query);
QString collectionOrderKey(const CollectionQuery &query);
QString collectionOrderBy(const CollectionQuery &query);
Q_DECLARE_METATYPE(CollectionQuery)
