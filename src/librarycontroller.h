#pragma once

#include "postmodel.h"
#include "artistcontroller.h"
#include "tagcontroller.h"
#include "windowstate.h"
#include "postselection.h"
#include "collectionquery.h"
#include <QQueue>
#include <QHash>
#include <QSet>
#include "postpagemodel.h"
#include "mcpwork.h"
#include "importworkspace.h"
#include "taggercontroller.h"

#include <QThread>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class LibraryWorker;
class AppearanceSettings;

class LibraryController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由应用创建")
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchChanged)
    Q_PROPERTY(QString collectionLabel READ collectionLabel NOTIFY searchChanged)
    Q_PROPERTY(int editTargetCount READ editTargetCount NOTIFY editChanged)
    Q_PROPERTY(int gridSelectedCount READ gridSelectedCount NOTIFY gridSelectionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool transferring READ transferring NOTIFY stateChanged)
    Q_PROPERTY(bool ordering READ ordering NOTIFY orderingChanged)
    Q_PROPERTY(QString postSortOrder READ postSortOrder WRITE setPostSortOrder NOTIFY filterChanged)
    Q_PROPERTY(bool collectionLoading READ collectionLoading NOTIFY postCountChanged)
    Q_PROPERTY(WindowState* windowState READ windowState CONSTANT)
    Q_PROPERTY(QString mediaDirectory READ mediaDirectory NOTIFY storagePathsChanged)
    Q_PROPERTY(QString thumbnailDirectory READ thumbnailDirectory NOTIFY storagePathsChanged)
    Q_PROPERTY(QStringList namespaceNames READ namespaceNames NOTIFY namespacesChanged)
    Q_PROPERTY(QStringList tagSuggestions READ tagSuggestions NOTIFY suggestionsChanged)
    Q_PROPERTY(QStringList sidebarTags READ sidebarTags NOTIFY sidebarTagsChanged)
    Q_PROPERTY(int sidebarTagLimit READ sidebarTagLimit WRITE setSidebarTagLimit NOTIFY sidebarTagLimitChanged)
    Q_PROPERTY(QVariantList visibilityFilters READ visibilityFilters NOTIFY filterChanged)
    Q_PROPERTY(bool canRestoreSelection READ canRestoreSelection NOTIFY selectionRestoreChanged)
    Q_PROPERTY(QStringList ratingFilter READ ratingFilter NOTIFY filterChanged)
    Q_PROPERTY(bool filtersSaving READ filtersSaving NOTIFY stateChanged)
    Q_PROPERTY(QAbstractItemModel *posts READ posts CONSTANT)
    Q_PROPERTY(QAbstractItemModel *gridPosts READ gridPosts CONSTANT)
    Q_PROPERTY(int gridPage READ gridPage NOTIFY gridPageChanged)
    Q_PROPERTY(int gridPageCount READ gridPageCount NOTIFY gridPageChanged)
    Q_PROPERTY(int gridPageSize READ gridPageSize WRITE setGridPageSize NOTIFY gridPageChanged)
    Q_PROPERTY(int postCount READ postCount NOTIFY postCountChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
    Q_PROPERTY(bool importing READ importing NOTIFY stateChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorOccurred)
    Q_PROPERTY(bool detailView READ detailView NOTIFY viewChanged)
    Q_PROPERTY(qint64 selectedPostId READ selectedPostId NOTIFY selectedPostChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY selectionPositionChanged)
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY selectionPositionChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY selectionPositionChanged)
    Q_PROPERTY(bool loadingPost READ loadingPost NOTIFY selectedPostChanged)
    Q_PROPERTY(QVariantMap selectedPost READ selectedPost NOTIFY selectedPostChanged)
    Q_PROPERTY(ArtistController* artists READ artists CONSTANT)
    Q_PROPERTY(ImportWorkspace* imports READ imports CONSTANT)
    Q_PROPERTY(TagController* tags READ tags CONSTANT)
    Q_PROPERTY(TaggerController* ai READ ai CONSTANT)
    Q_PROPERTY(bool fileEditing READ fileEditing NOTIFY editChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editChanged)
    Q_PROPERTY(bool batchEditing READ batchEditing NOTIFY editChanged)
    Q_PROPERTY(bool savingEdits READ savingEdits NOTIFY editChanged)
    Q_PROPERTY(bool editDirty READ editDirty NOTIFY editChanged)
    Q_PROPERTY(QString editTagsText READ editTagsText WRITE setEditTagsText NOTIFY editChanged)
    Q_PROPERTY(QString editSourcesText READ editSourcesText WRITE setEditSourcesText NOTIFY editChanged)
    Q_PROPERTY(QString editRating READ editRating WRITE setEditRating NOTIFY editChanged)
    Q_PROPERTY(QVariantList contentRatings READ contentRatings CONSTANT)

  public:
    explicit LibraryController(const QString &directory, QObject *parent = nullptr, const QString &windowStatePath = {}, const QString &aiSettingsPath = {});
    ~LibraryController() override;
    AppearanceSettings *createAppearanceSettings(const QString &path);

    int gridSelectedCount() const { return m_gridSelection.count(); }
    Q_INVOKABLE bool isGridSelected(int row) const { return m_gridSelection.contains(row); }
    Q_INVOKABLE void selectGridRow(int row, int modifiers);
    Q_INVOKABLE void prepareGridContext(int row);
    Q_INVOKABLE void selectGridPage();
    Q_INVOKABLE void clearGridSelection();
    Q_INVOKABLE void beginGridBox(bool additive);
    Q_INVOKABLE void updateGridBox(const QList<int> &rows);
    Q_INVOKABLE void requestDeleteSelection();
    Q_INVOKABLE void confirmDeletion();
    Q_INVOKABLE void cancelDeletion();
    bool busy() const { return transferring() || m_mutating || m_storageBusy || m_exportBusy || m_mcpWriteOperation != 0 || (m_tags && m_tags->busy()) || (m_ai && (m_ai->busy() || m_ai->saving())); }
    TaggerController *ai() const { return m_ai; }
    Q_INVOKABLE void generateTags(bool overwrite);
    Q_INVOKABLE void generateRating();
    void executeMcp(const McpWork &work);
    bool collectionLoading() const { return m_posts.loading(); }
    bool ordering() const { return m_ordering; }
    QString postSortOrder() const { return m_query.sortOrder; }
    void setPostSortOrder(const QString &order);
    Q_INVOKABLE void setOrdering(bool enabled);
    Q_INVOKABLE void movePost(qint64 id, qint64 target, bool after);
    bool transferring() const { return !m_transferKind.isEmpty(); }
    WindowState *windowState() const { return m_windowState; }
    Q_INVOKABLE void copyImage();
    Q_INVOKABLE void startExternalDrag(qint64 postId, bool useSelection = true);
    void startImportDrag(int row);
    Q_INVOKABLE void endExternalDragGesture();
    Q_INVOKABLE void cancelTransfer();
    QString mediaDirectory() const { return m_mediaDirectory; }
    QString thumbnailDirectory() const { return m_thumbnailDirectory; }
    QString searchText() const { return m_query.text; }
    QString collectionLabel() const { return m_query.label; }
    int editTargetCount() const { return batchEditing() ? int(m_editBatch.ids.size()) : fileEditing() ? 1 : 0; }
    Q_INVOKABLE void viewTag(const QString &tag, qint64 tagId = 0);
    Q_INVOKABLE void refineTag(const QString &tag, bool exclude);
    Q_INVOKABLE void importAction(const QString &taskId, const QString &action);
    Q_INVOKABLE void requestExportSelection();
    Q_INVOKABLE void startExport(const QUrl &directory);
    Q_INVOKABLE void cancelExport();
    Q_INVOKABLE void cancelExportDialog();
    QStringList namespaceNames() const { return m_namespaceNames; }
    QStringList tagSuggestions() const { return m_suggestions; }
    QStringList sidebarTags() const { return m_sidebarTags; }
    int sidebarTagLimit() const { return m_sidebarTagLimit; }
    void setSidebarTagLimit(int limit);
    QVariantList visibilityFilters() const;
    bool canRestoreSelection() const;
    QStringList ratingFilter() const { return m_query.ratings; }
    bool filtersSaving() const { return m_filtersSaving; }
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void suggestTags(const QString &prefix);
    Q_INVOKABLE void setVisibilityFilter(const QString &key, bool included);
    Q_INVOKABLE void setRatingEnabled(const QString &rating, bool included);
    Q_INVOKABLE void ensureThumbnail(qint64 id);
    Q_INVOKABLE void restorePost(qint64 id);
    Q_INVOKABLE void restoreSelection();
    Q_INVOKABLE void migrateStorage(bool originals, const QUrl &destination);
    QAbstractItemModel *posts();
    QAbstractItemModel *gridPosts();
    int gridPage() const;
    int gridPageCount() const;
    int gridPageSize() const;
    void setGridPageSize(int size);
    Q_INVOKABLE void setGridPage(int page);
    int postCount() const;
    bool ready() const;
    bool importing() const;
    QString errorDetails() const;
    bool detailView() const;
    qint64 selectedPostId() const;
    int selectedIndex() const;
    bool hasPrevious() const;
    bool hasNext() const;
    bool loadingPost() const;
    QVariantMap selectedPost() const;
    ArtistController *artists() const { return m_artists; }
    ImportWorkspace *imports() const { return m_imports; }
    bool startImport(const QList<ImportSource> &sources);
    TagController *tags() const { return m_tags; }
    bool fileEditing() const { return m_editPostId>0; }
    bool openArtistCollection(qint64 tagId,const QString &tag);
    bool openArtistCollections(const QList<qint64> &tagIds, const QStringList &tags);
    bool editing() const;
    bool batchEditing() const { return !m_editBatch.ids.isEmpty(); }
    bool savingEdits() const;
    bool editDirty() const;
    QString editTagsText() const;
    QString editSourcesText() const;
    QString editRating() const;
    QVariantList contentRatings() const;
    void setEditTagsText(const QString &text);
    void setEditSourcesText(const QString &text);
    void setEditRating(const QString &rating);
    Q_INVOKABLE void cycleEditRating(int direction);
    Q_INVOKABLE void importImages(const QList<QUrl> &urls, const QUrl &sourcePage = {});
    Q_INVOKABLE bool acceptsImageDrop(const QList<QUrl> &urls, const QString &html = {}) const;
    Q_INVOKABLE void importDroppedImages(const QList<QUrl> &urls, const QString &html, const QString &windowsHtml = {});
    Q_INVOKABLE void cancelImport();
    Q_INVOKABLE void openPost(qint64 postId);
    Q_INVOKABLE void selectPost(qint64 postId);
    Q_INVOKABLE void showGrid();
    Q_INVOKABLE void showDetails();
    Q_INVOKABLE void moveSelection(int direction);
    Q_INVOKABLE void beginEdit();
    Q_INVOKABLE void beginSelectionEdit();
    Q_INVOKABLE void confirmBatchEdit();
    Q_INVOKABLE void rejectBatchEdit();
    Q_INVOKABLE void cancelEdit();
    Q_INVOKABLE void saveEdit();

  signals:
    void mcpRequested(const McpWork &work);
    void mcpCompleted(qint64 operation, const QJsonObject &result);
    void mcpEditFinished(bool success, const QString &message);
    void orderingChanged();
    void movePostRequested(qint64 id, qint64 target, bool after, const CollectionQuery &filter, int queryGeneration, int operation);
    void fileEditStarting();
    void fileEditReturned();
    void viewportRestoreCancelled();
    void copyImageRequested(qint64 id, int generation);
    void dragRequested(const QList<qint64> &ids, int generation);
    void discardDragRequested(const QString &directory);
    void transferStarted(const QString &title);
    void transferAdvanced(int done, int total);
    void transferCompleted(const QString &message, const QString &severity, const QString &details);
    void sidebarTagsChanged();
    void sidebarTagLimitChanged();
    void sidebarTagsRequested(int limit, int generation);
    void namespacesChanged();
    void namespacesRequested(int generation);
    void searchChanged();
    void collectionOpened();
    void exportDirectoryRequested();
    void exportRequested(const PostRanges &ranges, const CollectionQuery &query, const QString &destination);
    void exportStarted();
    void exportAdvanced(int done, int total);
    void exportCompleted(int copied, int failed, bool cancelled, const QString &details);
    void gridSelectionChanged();
    void prepareDeletionRequested(const PostRanges &ranges, int generation);
    void deleteBatchRequested(const PostSelectionSnapshot &plan);
    void deletionConfirmationRequested(int count, int permanentCount);
    void deletionStarted(int total);
    void deletionAdvanced(int done, int total);
    void deletionCompleted(int deleted, int failed, const QString &message);
    void storagePathsChanged();
    void suggestionsChanged();
    void filterChanged();
    void filtersSaveRequested(const CollectionFilters &filters, int generation);
    void collectionRequested(const CollectionQuery &query, int generation);
    void locateRequested(qint64 id, int generation);
    void suggestionsRequested(const QString &prefix, int generation);
    void thumbnailRequested(qint64 id);
    void selectionRestoreChanged();
    void restoreSelectionRequested(const PostRanges &ranges, int generation);
    void restoreRequested(qint64 id);
    void storageRequested(bool originals, const QString &destination);
    void storageStarted();
    void storageAdvanced(qint64 processed, qint64 total);
    void storageCompleted(const QString &warning, const QString &error);
    void mutationCompleted(const QString &warning);
    void stateChanged();
    void postCountChanged();
    void gridPageChanged();
    void errorOccurred();
    void selectedPostChanged();
    void selectionPositionChanged();
    void viewChanged();
    void editChanged();
    void metadataSaved();
    void prepareEditBatchRequested(const PostRanges &ranges, int queryGeneration, int editGeneration);
    void saveEditBatchRequested(const QList<qint64> &ids, const PostMetadataPatch &patch, int editGeneration);
    void batchEditConfirmationRequested(const QString &message);
    void saveRequested(qint64 postId, const QStringList &tags, const QStringList &sources, const QString &rating);
    void postRequested(qint64 postId, int generation);
    void importRequested(const QList<ImportSource> &sources, const QString &taskId);
    void importStarted(int total, const QString &taskId);
    void importAdvanced(int processed, int total, const QString &taskId);
    void importCompleted(int imported, int duplicates, int failed, const QString &details, const QString &taskId);

  private:
    bool showCollection(const CollectionQuery &query, bool grid = true);
    void initializeSelection();
    void initializeMcp();
    void initializeCollection();
    void initializeFilters();
    void changeFilters(const CollectionFilters &filters);
    void applyFilters(const CollectionFilters &filters);
    void resumeFilterReload();
    CollectionQuery baseCollectionQuery() const;
    void initializeTags();
    void tagMutated(qint64 id, const QString &name, bool deleted);
    void refreshNamespaces();
    void refreshSidebarTags();
    void initializeTasks();
    void initializeTransfer();
    void initializeOrdering();
    void startTaggerTask(TaggerTask task);
    void captureEditReturn();
    void returnFromEdit();
    void finishTransfer(const QString &message, const QString &severity, const QString &details = {});
    bool beginDrag();
    void prepareSelectionDrag();
    void completeDrag(const PreparedDrag &payload, const QString &error, int generation);
    void initializeEditing();
    void saveBatchEdit();
    void setActivePost(qint64 id);
    void focusGridRow(int row);
    void reloadCollection();
    void pumpThumbnails();
    void reportError(const QString &message);
    void clearSelection();
    void reconcileSelection();
    void applyPost(const PostDetails &post);
    void invalidatePostRequests();

    bool m_ordering = false, m_sortSaving = false;
    qint64 m_mcpWriteOperation = 0;
    int m_sortOperation = 0;
    bool m_editReturnValid = false, m_editReturnDetail = false;
    int m_editReturnPage = 1, m_pendingEditReturnPage = 0;
    WindowState *m_windowState = nullptr;
    AppearanceSettings *m_appearance = nullptr;
    QString m_transferKind;
    int m_transferGeneration = 0;
    QString m_transferRoot;
    PostRanges m_dragRanges;
    int m_dragQueryGeneration = 0;
    bool m_dragWaiting = false;
    TransferCancellation m_dragCancellation;
    bool m_transferCancelled = false, m_nativeDrag = false;
    ArtistController *m_artists=nullptr;
    ImportWorkspace *m_imports=nullptr;
    TagController *m_tags=nullptr;
    TaggerController *m_ai=nullptr;
    PostModel m_posts;
    PostPageModel m_gridPosts;
    PostSelection m_gridSelection;
    int m_pendingGridFocus = -1;
    bool m_preparingDeletion = false;
    PostSelectionSnapshot m_deletionPlan;
    QThread m_thread;
    LibraryWorker *m_worker;
    bool m_ready = false;
    bool m_importing = false;
    qint64 m_importSerial = 0;
    QString m_activeImport;
    QHash<QString, ImportBatchResult> m_importResults;
    QQueue<QString> m_importOrder;
    bool m_exportBusy = false, m_exportRunning = false;
    PostRanges m_exportRanges;
    CollectionQuery m_exportQuery;
    QString m_errorDetails;
    qint64 m_selectedPostId = 0;
    int m_selectedRow = -1;
    int m_pendingRow = -1;
    int m_detailFallbackRow = -1;
    bool m_editNextDetail = false;
    bool m_locating = false;
    bool m_mutating = false;
    bool m_storageBusy = false;
    CollectionQuery m_query;
    CollectionFilters m_savedFilters;
    int m_filtersGeneration = 0;
    bool m_filtersSaving = false, m_filterReloadPending = false;
    QString m_mediaDirectory, m_thumbnailDirectory;
    QStringList m_namespaceNames;
    int m_namespaceGeneration = 0;
    QStringList m_suggestions;
    int m_suggestionGeneration = 0;
    QStringList m_sidebarTags;
    int m_sidebarTagLimit = 0, m_sidebarTagsGeneration = 0;
    QTimer m_sidebarTagsTimer;
    QQueue<qint64> m_thumbnailQueue;
    QSet<qint64> m_thumbnailChecked;
    qint64 m_thumbnailInFlight = 0;
    int m_requestedGridPageSize = GridPreferences::DefaultPageSize;
    bool m_detailView = false;
    int m_postGeneration = 0;
    bool m_loadingPost = false;
    QVariantMap m_selectedPost;
    PostEditBatch m_editBatch;
    PostMetadataPatch m_pendingPatch;
    int m_editGeneration = 0;
    bool m_preparingBatch = false;
    bool m_confirmingBatch = false;
    qint64 m_editPostId = 0;
    bool m_savingEdits = false;
    QStringList m_originalTags;
    QString m_initialTagsText;
    QString m_initialSourcesText;
    QString m_editTagsText;
    QString m_editSourcesText;
    QString m_initialRating = ContentRating::Unrated;
    QString m_editRating = ContentRating::Unrated;
};
