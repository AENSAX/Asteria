#pragma once

#include "librarytypes.h"
#include "artisttypes.h"
#include "tagtypes.h"
#include "mediatransfertypes.h"
#include "collectionquery.h"
#include "taggertypes.h"

#include <QSqlDatabase>
#include <QLockFile>
#include <functional>

// Synchronous storage operations. Create, use and destroy on one worker thread.
class LibraryStore {
public:
    explicit LibraryStore(QString directory);
    ~LibraryStore();
    LibraryStore(const LibraryStore &) = delete;
    LibraryStore &operator=(const LibraryStore &) = delete;

    void open();
    TaggerPlan taggerPlan(const PostRanges &ranges,const CollectionQuery &filter,const TaggerCancellation &cancel,bool ratingOnly=false);
    void applyGeneratedRating(const TaggerTarget &target,const QString &rating,const TaggerCancellation &cancel);
    void applyGeneratedTags(const TaggerTarget &target,const QStringList &tags,bool overwrite,const TaggerCancellation &cancel);
    CollectionFilters collectionFilters(QString *warning = nullptr);
    void saveCollectionFilters(const CollectionFilters &filters, const std::function<bool()> &current = {});
    ArtistPage artistPage(const QString &search,int offset,qint64 preferredId,const std::function<bool()> &current={});
    ArtistProfile artistProfile(qint64 id);
    void deleteArtist(qint64 id, const QString &baseline);
    ArtistProfile saveArtist(qint64 id,const QString &baseline,const ArtistDraft &draft);
    TagPage tagPage(const TagDirectoryQuery &filter, const std::function<bool()> &current = {});
    TagSnapshot tagSnapshot(qint64 id, const std::function<bool()> &current = {}, bool withBaseline = true);
    QString renameTag(const TagSnapshot &snapshot, const QString &nameSpace, const QString &name, const std::function<bool()> &current = {});
    void deleteTag(const TagSnapshot &snapshot, const std::function<bool()> &current = {});
    qint64 createImportTask();
    ImportOutcome importImage(const QString &sourcePath, qint64 importTaskId,
                              const QString &sourceUrl = {}, const QString &originalName = {});
    PostPage page(int offset, int limit = 200, const CollectionQuery &filter = {}, int knownTotal = -1);
    int positionOf(qint64 postId, const CollectionQuery &filter);
    void movePost(qint64 id, qint64 target, bool after, const CollectionQuery &filter, const std::function<bool()> &current = {});
    QStringList suggestTags(const QString &prefix);
    QStringList tagsInCreationOrder(int limit);
    QStringList namespaces();
    QUrl ensureThumbnail(qint64 postId);
    PostSelectionSnapshot resolveSelection(const PostRanges &ranges,const CollectionQuery &filter);
    void setTrashed(qint64 postId, bool trashed);
    int restoreSelection(const PostRanges &ranges, const CollectionQuery &filter);
    QString permanentlyDelete(qint64 postId);
    QString migrateStorage(bool originals, const QString &destination, const std::function<void(qint64,qint64)> &progress);
    QString mediaDirectory() const;
    QString thumbnailDirectory() const;
    PostDetails post(qint64 postId);
    PostDetails savePost(qint64 postId, const QStringList &tags, const QStringList &sources, const QString &rating,
                         const std::function<bool()> &current = {});
    PostEditBatch editBatch(const PostRanges &ranges, const CollectionQuery &filter);
    void saveBatch(const QList<qint64> &ids, const PostMetadataPatch &patch);
    ExportResult exportFiles(const PostRanges &ranges, const CollectionQuery &filter, const QString &destination,
                             const std::function<bool()> &cancelled, const std::function<void(int,int)> &progress);
    QImage clipboardImage(qint64 id, const std::function<bool()> &cancelled);
    PreparedDrag prepareDrag(const QList<qint64> &ids, const std::function<bool()> &cancelled, const std::function<void(int,int)> &progress);
    void discardDrag(const QString &directory);
    void cleanDragCache();
    QString databasePath() const;

private:
    ExportResult exportPosts(QList<qint64> ids,const QString &destination,const std::function<bool()> &cancelled,const std::function<void(int,int)> &progress);
    qint64 ensureTag(const QString &raw);
    QString thumbnailPath(const QByteArray &hash) const;
    QString originalPath(const QString &relativePath) const;
    void recoverFileOperations();

    QString m_directory;
    QString m_connectionName;
    QSqlDatabase m_database;
    QLockFile m_lock;
    QString m_mediaDirectory;
    QString m_thumbnailDirectory;
    QVariantList m_tagNamespaces;
};
