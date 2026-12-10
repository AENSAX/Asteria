#pragma once
#include "importtypes.h"

#include <QList>
#include <QMetaType>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace ContentRating {
inline const QString Unrated = QStringLiteral("unrated");
inline const QString General = QStringLiteral("general");
inline const QString Sensitive = QStringLiteral("sensitive");
inline const QString Questionable = QStringLiteral("questionable");
inline const QString Explicit = QStringLiteral("explicit");
// Assigned grades only; Unrated is a separate workflow state, not a model output.
inline const QStringList &grades()
{
    static const QStringList values{General, Sensitive, Questionable, Explicit};
    return values;
}
inline bool isValid(const QString &value)
{
    return value == Unrated || grades().contains(value);
}
inline bool visible(const QString &value, bool includeRated, bool includeUnrated, const QStringList &ratings)
{
    return value == Unrated ? includeUnrated : includeRated && ratings.contains(value);
}
inline QStringList ordered(const QStringList &values)
{
    QStringList result;
    for (const auto &value : grades())
        if (values.contains(value)) result.append(value);
    return result;
}
}

struct PostRecord {
    qint64 id = 0;
    QString fileName;
    QUrl thumbnailUrl;
    QString rating = ContentRating::Unrated;
    bool trashed = false;
};

struct PostPage {
    QList<PostRecord> records;
    int totalCount = 0;
};

struct PostDetails {
    qint64 id = 0;
    QString fileName;
    QUrl mediaUrl;
    QString mimeType;
    QSize imageSize;
    QStringList tags;
    bool animated = false;
    struct TagGroup {
        QString nameSpace;
        QStringList values;
    };
    QList<TagGroup> tagGroups;
    qint64 sizeBytes = 0;
    qint64 importedAt = 0;
    qint64 importTaskId = 0;
    QString extension;
    QStringList sources;
    QString rating = ContentRating::Unrated;
    bool trashed = false;
    QUrl thumbnailUrl;
};

Q_DECLARE_METATYPE(PostPage)
Q_DECLARE_METATYPE(PostDetails)

using PostRanges = QList<QPair<int,int>>;
struct PostSelectionSnapshot {
    QList<qint64> active;
    QList<qint64> trashed;
    int count() const { return int(active.size()+trashed.size()); }
};
Q_DECLARE_METATYPE(PostRanges)
Q_DECLARE_METATYPE(PostSelectionSnapshot)

struct PostEditBatch {
    QList<qint64> ids;
    QStringList tags;
    QStringList sources;
};
struct PostMetadataPatch {
    QStringList addedTags, removedTags, addedSources, removedSources;
    QString rating; // Empty leaves each file's rating unchanged.
};
Q_DECLARE_METATYPE(PostEditBatch)
Q_DECLARE_METATYPE(PostMetadataPatch)

struct ExportResult {
    int copied = 0, failed = 0;
    bool cancelled = false;
    QStringList errors;
};
Q_DECLARE_METATYPE(ExportResult)
