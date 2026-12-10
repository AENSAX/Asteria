#pragma once

#include "librarytypes.h"
#include "artisttypes.h"
#include "tagtypes.h"
#include "windowpreferences.h"
#include "mediatransfertypes.h"
#include "collectionquery.h"
#include "mcpwork.h"
#include "taggertypes.h"

#include <QObject>
#include <QStringList>

#include <memory>
#include <atomic>

class LibraryStore;

class LibraryWorker : public QObject
{
    Q_OBJECT

  public:
    explicit LibraryWorker(QString directory);
    ~LibraryWorker() override;
    // Cross-thread cancellation setters only touch atomic markers, never the store.
    void setWindowPreferencesGeneration(int value) { m_windowPreferencesGeneration.store(value); }
    void setAppearanceGeneration(int value) { m_appearanceGeneration.store(value); }
    void setTransferGeneration(int value) { m_transferGeneration.store(value); }
    void setTransferCancelled(bool value) { m_transferCancelled.store(value); }
    void setTagListGeneration(int value) { m_tagListGeneration.store(value); }
    void setTagDetailGeneration(int value) { m_tagDetailGeneration.store(value); }
    void setTagActionGeneration(int value) { m_tagActionGeneration.store(value); }
    void setArtistListGeneration(int value) { m_artistListGeneration.store(value); }
    void setArtistDetailGeneration(int value) { m_artistDetailGeneration.store(value); }
    void setPostGeneration(int generation);
    void setNamespaceGeneration(int value) { m_namespaceGeneration.store(value); }
    void setExportCancelled(bool value) { m_exportCancelled.store(value); }
    void setImportCancelled(bool value) { m_importCancelled.store(value); }
    void setQueryGeneration(int generation);
    void setSuggestionGeneration(int generation) { m_suggestionGeneration.store(generation); }
    void setSidebarTagsGeneration(int value) { m_sidebarTagsGeneration.store(value); }
    void setFiltersGeneration(int value) { m_filtersGeneration.store(value); }

  public slots:
    void prepareTagging(const PostRanges &ranges,int queryGeneration,bool ratingOnly,int operation,const TaggerCancellation &cancel);
    void applyGeneratedRating(const TaggerTarget &target,const QString &rating,int operation,const TaggerCancellation &cancel);
    void applyGeneratedTags(const TaggerTarget &target,const QStringList &tags,bool overwrite,int operation,const TaggerCancellation &cancel);
    void executeMcp(const McpWork &work);
    void loadAppearancePreferences(const QString &path);
    void saveAppearancePreferences(const QString &path, const QByteArray &data, int generation);
    void loadWindowPreferences(const QString &path);
    void saveWindowPreferences(const QString &path, const WindowPreferences &value, int generation);
    void copyImage(qint64 id, int generation);
    void prepareDrag(const QList<qint64> &ids, int generation);
    void discardDrag(const QString &directory);
    void fetchTagPage(const TagDirectoryQuery &filter, int generation);
    void fetchTagSnapshot(qint64 id, int generation, bool withBaseline);
    void renameTag(const TagSnapshot &snapshot, const QString &nameSpace, const QString &name, int generation);
    void deleteTag(const TagSnapshot &snapshot, int generation);
    void initialize();
    void saveFilters(const CollectionFilters &filters, int generation);
    void fetchNamespaces(int generation);
    void fetchSidebarTags(int limit, int generation);
    void deleteArtist(qint64 id, const QString &baseline, int generation);
    void exportFiles(const PostRanges &ranges, const CollectionQuery &query, const QString &destination);
    void fetchArtists(const QString &text,int offset,qint64 preferredId,int generation);
    void fetchArtist(qint64 id,int generation);
    void saveArtist(qint64 id,const QString &baseline,const ArtistDraft &draft,int generation);
    void setCollection(const CollectionQuery &query, int generation);
    void movePost(qint64 id, qint64 target, bool after, const CollectionQuery &filter, int queryGeneration, int operation);
    void locatePost(qint64 id, int generation);
    void suggestTags(const QString &prefix, int generation);
    void ensureThumbnail(qint64 id);
    void prepareDeletion(const PostRanges &ranges, int generation);
    void deleteBatch(const PostSelectionSnapshot &plan);
    void restorePost(qint64 id);
    void restoreSelection(const PostRanges &ranges, int generation);
    void migrateStorage(bool originals, const QString &destination);
    void fetchPage(int offset, int generation);
    void fetchPost(qint64 postId, int generation);
    void savePost(qint64 postId, const QStringList &tags, const QStringList &sources, const QString &rating);
    void prepareEditBatch(const PostRanges &ranges, int queryGeneration, int editGeneration);
    void saveEditBatch(const QList<qint64> &ids, const PostMetadataPatch &patch, int editGeneration);
    void importFiles(const QList<ImportSource> &sources, const QString &taskId);

  signals:
    void taggingPrepared(const TaggerPlan &plan,const QString &error,int operation);
    void generatedMetadataApplied(qint64 postId,const QString &error,int operation);
    void mcpFinished(qint64 operation, const QJsonObject &result);
    void appearancePreferencesLoaded(const QByteArray &data, const QString &error);
    void appearancePreferencesSaved(const QByteArray &data, int generation, const QString &error);
    void windowPreferencesLoaded(const WindowPreferences &value, const QString &warning);
    void windowPreferencesSaved(int generation, const QString &error);
    void imageCopied(const QImage &image, const QString &error, int generation);
    void dragPrepared(const PreparedDrag &payload, const QString &error, int generation);
    void transferProgress(int done, int total);
    void postMoved(const QString &error, int operation);
    void tagPageLoaded(const TagPage &page, int generation);
    void tagPageFailed(const QString &message, int generation);
    void tagSnapshotLoaded(const TagSnapshot &snapshot, int generation);
    void tagSnapshotFailed(const QString &message, int generation);
    void tagMutated(qint64 id, const QString &name, bool deleted, int generation);
    void tagMutationFailed(const QString &message, int generation);
    void sidebarTagsLoaded(const QStringList &tags, int generation);
    void sidebarTagsFailed(const QString &message, int generation);
    void artistsLoaded(const ArtistPage &page,int offset,int generation);
    void artistsFailed(const QString &message,int generation);
    void artistLoaded(const ArtistProfile &profile,int generation);
    void artistFailed(qint64 id,const QString &message,int generation);
    void artistSaved(const ArtistProfile &profile,int generation);
    void artistSaveFailed(const QString &message,int generation);
    void namespacesLoaded(const QStringList &names, int generation);
    void namespacesFailed(const QString &message, int generation);
    void storagePathsChanged(const QString &media, const QString &thumbnails);
    void positionLoaded(qint64 id, int row, int generation);
    void suggestionsLoaded(const QStringList &tags, int generation);
    void thumbnailReady(qint64 id, const QUrl &url);
    void deletionPrepared(const PostSelectionSnapshot &plan);
    void deletionProgress(int done, int total);
    void postsRemoved(const QList<qint64> &ids);
    void deletionFinished(int deleted, int failed, const QString &message);
    void mutationFinished(const QString &warning, const QString &error);
    void storageProgress(qint64 processed, qint64 total);
    void storageFinished(const QString &warning, const QString &error);
    void ready(const CollectionFilters &filters, const QString &warning);
    void filtersSaved(const CollectionFilters &filters, int generation);
    void filtersSaveFailed(const QString &message, int generation);
    void initializationFailed(const QString &message);
    void pageLoaded(const PostPage &page, int offset, int generation);
    void pageFailed(const QString &message, int generation);
    void postLoaded(const PostDetails &post, int generation);
    void postFailed(const QString &message, int generation);
    void editBatchPrepared(const PostEditBatch &batch, int editGeneration);
    void editBatchSaved(int editGeneration);
    void editBatchFailed(const QString &message, int editGeneration);
    void postSaved(const PostDetails &post);
    void postSaveFailed(qint64 postId, const QString &message);
    void importProgress(int processed, int total, const QString &taskId);
    void importTaskAllocated(qint64 id, const QString &taskId);
    void importItemsFinished(const QList<ImportItemResult> &items, const QString &taskId);
    void importFinished(const ImportBatchResult &result, const QString &taskId);
    void exportProgress(int done, int total);
    void exportFinished(const ExportResult &result);
    void artistDeleted(qint64 id, int generation);
    void artistDeleteFailed(const QString &message, int generation);

  private:
    std::atomic_int m_windowPreferencesGeneration{0}, m_transferGeneration{0};
    std::atomic_int m_appearanceGeneration{0};
    int m_savedAppearanceGeneration = 0;
    std::atomic_bool m_transferCancelled{false};
    std::atomic_int m_tagListGeneration{0}, m_tagDetailGeneration{0}, m_tagActionGeneration{0};
    std::atomic_int m_artistListGeneration{0},m_artistDetailGeneration{0};
    QString m_directory;
    std::unique_ptr<LibraryStore> m_store;
    std::atomic_int m_postGeneration{0};
    std::atomic_int m_queryGeneration{0};
    CollectionQuery m_query;
    std::atomic_int m_suggestionGeneration{0};
    std::atomic_int m_sidebarTagsGeneration{0};
    std::atomic_int m_filtersGeneration{0};
    int m_knownTotal = -1;
    std::atomic_int m_namespaceGeneration{0};
    std::atomic_bool m_exportCancelled{false};
    std::atomic_bool m_importCancelled{false};
};
