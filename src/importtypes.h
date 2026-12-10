#pragma once

#include <QList>
#include <QMetaType>
#include <QStringList>
#include <QUrl>

namespace ImportLimits {
inline constexpr int Candidates = 100000;
inline constexpr int PendingPreviews = 32;
inline constexpr int CachedPreviews = 512;
inline constexpr int ThumbnailEdge = 640;
inline constexpr qint64 CacheBytes = 256LL * 1024 * 1024;
inline constexpr int ResultBatch = 128;
inline constexpr int UpdateIntervalMs = 50;
}

enum class ImportStatus { Pending, Added, Duplicate, Failed, Unprocessed };
inline QString importStatusKey(ImportStatus status)
{
    switch (status) {
    case ImportStatus::Added: return QStringLiteral("added");
    case ImportStatus::Duplicate: return QStringLiteral("duplicate");
    case ImportStatus::Failed: return QStringLiteral("failed");
    case ImportStatus::Unprocessed: return QStringLiteral("unprocessed");
    default: return {};
    }
}

struct ImportOutcome { qint64 postId = 0; bool added = false; };
struct ImportSource {
    QUrl url;
    QUrl sourcePage;
    QUrl preparedUrl; // Preview worker owns these bytes until the database worker finishes.
};
struct ImportItemResult {
    int item = -1;
    ImportStatus status = ImportStatus::Pending;
    QString error;
};
struct ImportBatchResult {
    qint64 importTaskId = 0;
    QList<qint64> duplicateIds;
    QList<ImportSource> failedSources;
    QStringList errors;
    int imported = 0, duplicates = 0, failed = 0;
    bool cancelled = false;
};
Q_DECLARE_METATYPE(QList<ImportSource>)
Q_DECLARE_METATYPE(QList<ImportItemResult>)
Q_DECLARE_METATYPE(ImportBatchResult)
