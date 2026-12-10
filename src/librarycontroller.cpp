#include "librarycontroller.h"
#include "libraryworker.h"
#include "appearancesettings.h"

#include <QDebug>
#include <QDir>
#include <QCoreApplication>

LibraryController::LibraryController(const QString &directory, QObject *parent, const QString &windowStatePath, const QString &aiSettingsPath)
    : QObject(parent), m_gridPosts(&m_posts), m_gridSelection(&m_posts), m_worker(new LibraryWorker(directory))
{
    m_transferRoot = QDir(directory).absoluteFilePath("transfers");
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::started, m_worker, &LibraryWorker::initialize);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    initializeTags();
    initializeFilters();
    initializeSelection();
    initializeCollection();
    initializeTasks();
    initializeMcp();
    initializeTransfer();
    initializeOrdering();
    m_windowState = new WindowState(windowStatePath.isEmpty() ? QDir(directory).filePath("window.json") : windowStatePath, m_worker, this);
    connect(m_windowState, &WindowState::errorOccurred, this, &LibraryController::reportError);
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
        m_ai->shutdown();
        m_imports->shutdown();
        m_thread.requestInterruption();
        m_worker->setExportCancelled(true);
        m_worker->setTransferCancelled(true);
        m_windowState->flush();
        if (m_appearance) m_appearance->flush();
    });
    initializeEditing();
    connect(m_worker, &LibraryWorker::ready, this, [this](const CollectionFilters &filters, const QString &warning) {
        static_cast<CollectionFilters &>(m_query) = m_savedFilters = filters;
        emit filterChanged();
        m_ready = true;
        emit stateChanged();
        reloadCollection();
        refreshNamespaces();
        refreshSidebarTags();
        if (!warning.isEmpty()) reportError(warning);
    });
    connect(m_worker, &LibraryWorker::initializationFailed, this, [this](const QString &message) {
        emit stateChanged();
        reportError(message);
    });
    m_artists = new ArtistController(this, m_worker);
    m_tags = new TagController(this, m_worker);
    m_imports = new ImportWorkspace(this);
    connect(m_imports, &ImportWorkspace::dragPrepared, this, &LibraryController::completeDrag);
    m_ai = new TaggerController(aiSettingsPath.isEmpty() ? QDir(directory).filePath("ai.json") : aiSettingsPath, m_worker, this);
    connect(m_ai,&TaggerController::changed,this,&LibraryController::stateChanged);
    connect(m_ai,&TaggerController::metadataUpdated,this,[this]{reloadCollection();emit metadataSaved();});
    connect(m_tags, &TagController::editChanged, this, [this] {
        if (!editing()) setGridPageSize(m_requestedGridPageSize);
        emit editChanged();
    });
    connect(m_tags, &TagController::stateChanged, this, [this, previousBusy = false]() mutable {
        const bool current = m_tags->busy();
        if (current == previousBusy) return;
        previousBusy = current;
        emit stateChanged();
    });
    connect(m_tags, &TagController::mutated, this, &LibraryController::tagMutated);
    connect(m_artists, &ArtistController::saved, this, [this] {
        refreshNamespaces();
        refreshSidebarTags();
    });
    connect(m_artists, &ArtistController::editChanged, this, [this] {
        if (!editing())
            setGridPageSize(m_requestedGridPageSize);
        emit editChanged();
    });
    m_thread.setObjectName(QStringLiteral("Asteria library"));
    m_thread.start();
}

LibraryController::~LibraryController()
{
    m_ai->shutdown();
    m_imports->shutdown();
    m_thread.requestInterruption();
    m_worker->setExportCancelled(true);
    m_worker->setTransferCancelled(true);
    if (m_thread.isRunning()) m_windowState->flush();
    if (m_thread.isRunning() && m_appearance) m_appearance->flush();
    if (m_filtersSaving && m_thread.isRunning()) {
        const CollectionFilters filters = m_query;
        const int generation = m_filtersGeneration;
        QMetaObject::invokeMethod(m_worker, [worker = m_worker, filters, generation] {
            worker->saveFilters(filters, generation);
        }, Qt::BlockingQueuedConnection);
    }
    m_thread.quit();
    m_thread.wait();
}

bool LibraryController::ready() const { return m_ready; }
AppearanceSettings *LibraryController::createAppearanceSettings(const QString &path)
{
    if (!m_appearance) m_appearance = new AppearanceSettings(path, m_worker, this);
    return m_appearance;
}
bool LibraryController::importing() const { return m_importing; }
QString LibraryController::errorDetails() const { return m_errorDetails; }
bool LibraryController::detailView() const { return m_detailView; }
qint64 LibraryController::selectedPostId() const { return m_selectedPostId; }
int LibraryController::selectedIndex() const { return m_selectedRow; }
bool LibraryController::hasPrevious() const { return selectedIndex() > 0; }
bool LibraryController::hasNext() const
{
    const int row = selectedIndex();
    return row >= 0 && row + 1 < m_posts.totalCount();
}
bool LibraryController::loadingPost() const { return m_loadingPost; }
QVariantMap LibraryController::selectedPost() const { return m_selectedPost; }
bool LibraryController::editing() const { return fileEditing() || (m_artists && m_artists->editing()) || (m_tags && m_tags->editing()); }
bool LibraryController::savingEdits() const
{
    return m_savingEdits || m_confirmingBatch || (m_artists && m_artists->saving()) || (m_tags && m_tags->saving());
}
bool LibraryController::editDirty() const
{
    return (m_tags && m_tags->dirty()) || (m_artists && m_artists->dirty()) ||
           (fileEditing() && (m_editTagsText != m_initialTagsText || m_editSourcesText != m_initialSourcesText ||
                              m_editRating != m_initialRating));
}
QString LibraryController::editTagsText() const { return m_editTagsText; }
QString LibraryController::editSourcesText() const { return m_editSourcesText; }
QString LibraryController::editRating() const { return m_editRating; }

QVariantList LibraryController::contentRatings() const
{
    return {QVariantMap{{"value", ContentRating::Explicit}, {"label", tr("露骨")}},
            QVariantMap{{"value", ContentRating::Questionable}, {"label", tr("高度敏感")}},
            QVariantMap{{"value", ContentRating::Sensitive}, {"label", tr("敏感")}},
            QVariantMap{{"value", ContentRating::General}, {"label", tr("普通")}},
            QVariantMap{{"value", ContentRating::Unrated}, {"label", tr("未分级")}}};
}

void LibraryController::applyPost(const PostDetails &post)
{
    QVariantList tagGroups;
    for (const auto &group : post.tagGroups)
        tagGroups.append(
            QVariantMap{{QStringLiteral("namespace"), group.nameSpace}, {QStringLiteral("values"), group.values}});
    m_selectedPost = {{QStringLiteral("postId"), post.id},
                      {QStringLiteral("fileName"), post.fileName},
                      {QStringLiteral("mediaUrl"), post.mediaUrl},
                      {QStringLiteral("mimeType"), post.mimeType},
                      {QStringLiteral("imageWidth"), post.imageSize.width()},
                      {QStringLiteral("imageHeight"), post.imageSize.height()},
                      {QStringLiteral("tags"), post.tags},
                      {QStringLiteral("tagGroups"), tagGroups},
                      {QStringLiteral("sources"), post.sources},
                      {QStringLiteral("sizeBytes"), post.sizeBytes},
                      {QStringLiteral("importedAt"), post.importedAt},
                      {QStringLiteral("importTaskId"), QString::number(post.importTaskId)},
                      {QStringLiteral("extension"), post.extension},
                      {QStringLiteral("animated"), post.animated}};
    m_selectedPost.insert(QStringLiteral("rating"), post.rating);
    m_selectedPost.insert(QStringLiteral("trashed"), post.trashed);
    m_selectedPost.insert(QStringLiteral("thumbnailUrl"), post.thumbnailUrl);
    for (const auto &option : contentRatings()) {
        const auto entry = option.toMap();
        if (entry.value(QStringLiteral("value")).toString() == post.rating) {
            m_selectedPost.insert(QStringLiteral("ratingLabel"), entry.value(QStringLiteral("label")));
            break;
        }
    }
    m_loadingPost = false;
    emit selectedPostChanged();
    if (m_editNextDetail) reconcileSelection();
}

void LibraryController::reportError(const QString &message)
{
    m_errorDetails = message;
    qWarning().noquote() << message;
    emit errorOccurred();
}
