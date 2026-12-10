#include "librarycontroller.h"
#include "libraryworker.h"
#include "imagedrop.h"

void LibraryController::initializeTasks()
{
    connect(this, &LibraryController::restoreRequested, m_worker, &LibraryWorker::restorePost);
    connect(this, &LibraryController::restoreSelectionRequested, m_worker, &LibraryWorker::restoreSelection);
    connect(m_worker, &LibraryWorker::mutationFinished, this, [this](const QString &warning, const QString &error) {
        m_mutating = false;
        emit stateChanged();
        if (!error.isEmpty()) {
            reportError(error);
            pumpThumbnails();
            if (m_loadingPost && m_selectedPostId) emit postRequested(m_selectedPostId, m_postGeneration);
        } else {
            reloadCollection();
            emit mutationCompleted(warning);
        }
    });
    connect(this, &LibraryController::storageRequested, m_worker, &LibraryWorker::migrateStorage);
    connect(m_worker, &LibraryWorker::storagePathsChanged, this,
            [this](const QString &media, const QString &thumbnails) {
                m_mediaDirectory = media;
                m_thumbnailDirectory = thumbnails;
                emit storagePathsChanged();
            });
    connect(m_worker, &LibraryWorker::storageProgress, this, &LibraryController::storageAdvanced);
    connect(m_worker, &LibraryWorker::storageFinished, this, [this](const QString &warning, const QString &error) {
        m_storageBusy = false;
        emit stateChanged();
        reloadCollection();
        emit storageCompleted(warning, error);
    });
    connect(this, &LibraryController::importRequested, m_worker, &LibraryWorker::importFiles);
    connect(m_worker, &LibraryWorker::importProgress, this,
            [this](int processed, int total, const QString &taskId) {
                if (taskId == m_activeImport) emit importAdvanced(processed, total, taskId);
            });
    connect(m_worker, &LibraryWorker::importTaskAllocated, this, [this](qint64 id, const QString &taskId) {
        if (taskId == m_activeImport) m_imports->allocated(id);
    });
    connect(m_worker, &LibraryWorker::importItemsFinished, this,
        [this](const QList<ImportItemResult> &items, const QString &taskId) {
            if (taskId == m_activeImport) m_imports->applyResults(items);
        });
    connect(
        m_worker, &LibraryWorker::importFinished, this, [this](const ImportBatchResult &result, const QString &taskId) {
            if (taskId != m_activeImport)
                return;
            m_importing = false;
            m_activeImport.clear();
            m_imports->finish(result);
            m_importResults.insert(taskId, result);
            m_importOrder.enqueue(taskId);
            while (m_importOrder.size() > 3)
                m_importResults.remove(m_importOrder.dequeue());
            emit stateChanged();
            reloadCollection();
            emit importCompleted(result.imported, result.duplicates, result.failed, result.errors.join('\n'), taskId);
        });
    connect(m_worker, &LibraryWorker::postsRemoved, this, [this](const QList<qint64> &ids) {
        const QSet<qint64> removed(ids.begin(), ids.end());
        const auto gone = [&removed](qint64 id) { return removed.contains(id); };
        // SQLite can reuse deleted row IDs. Session snapshots must forget successful deletions first.
        m_query.postIds.removeIf(gone);
        for (auto &result : m_importResults) {
            result.duplicateIds.removeIf(gone);
        }
    });
    connect(this, &LibraryController::exportRequested, m_worker, &LibraryWorker::exportFiles);
    connect(m_worker, &LibraryWorker::exportProgress, this, &LibraryController::exportAdvanced);
    connect(m_worker, &LibraryWorker::exportFinished, this, [this](const ExportResult &result) {
        if (!m_exportRunning)
            return;
        m_exportBusy = m_exportRunning = false;
        m_exportRanges.clear();
        m_exportQuery = {};
        emit stateChanged();
        pumpThumbnails();
        emit exportCompleted(result.copied, result.failed, result.cancelled, result.errors.join('\n'));
    });
}

bool LibraryController::acceptsImageDrop(const QList<QUrl> &urls, const QString &html) const
{
    if (!m_imports->canAdd())
        return false;
    return !ImageDrop::imageUrls(urls, html).isEmpty();
}

void LibraryController::importDroppedImages(const QList<QUrl> &urls, const QString &html, const QString &windowsHtml)
{
    if (!acceptsImageDrop(urls, html)) return;
    const auto images = ImageDrop::imageUrls(urls, html);
    importImages(images, ImageDrop::pageUrl(windowsHtml, images, html));
}

void LibraryController::cancelImport()
{
    if (m_importing) m_worker->setImportCancelled(true);
}

void LibraryController::importImages(const QList<QUrl> &urls, const QUrl &sourcePage)
{
    QList<ImportSource> sources;
    sources.reserve(urls.size());
    const auto page = ImageDrop::isWebUrl(sourcePage) ? sourcePage : QUrl();
    for (const auto &url : urls) sources.append({url, page, {}});
    m_imports->addSources(sources);
}

bool LibraryController::startImport(const QList<ImportSource> &sources)
{
    if (!m_ready || m_importing || busy() || editing() || sources.isEmpty()) return false;
    for (const auto &source : sources) {
        const auto &url = source.url;
        if (!url.isLocalFile() && !ImageDrop::isWebUrl(url)) {
            reportError(tr("请选择本地图片或 HTTP/HTTPS 图片网址"));
            return false;
        }
    }
    m_worker->setImportCancelled(false);
    m_importing = true;
    emit stateChanged();
    m_activeImport = QStringLiteral("import-%1").arg(++m_importSerial);
    emit importStarted(int(sources.size()), m_activeImport);
    emit importRequested(sources, m_activeImport);
    return true;
}

void LibraryController::restorePost(qint64 id)
{
    if (!m_ready || busy() || importing() || editing() || !id)
        return;
    m_mutating = true;
    invalidatePostRequests();
    emit stateChanged();
    emit restoreRequested(id);
}
void LibraryController::migrateStorage(bool originals, const QUrl &destination)
{
    if (!m_ready || busy() || importing() || editing())
        return;
    if (!destination.isLocalFile()) {
        reportError(tr("请选择本地目录"));
        return;
    }
    m_storageBusy = true;
    invalidatePostRequests();
    emit stateChanged();
    emit storageStarted();
    emit storageRequested(originals, destination.toLocalFile());
}

void LibraryController::importAction(const QString &taskId, const QString &action)
{
    if (!m_ready || editing() || busy() || importing() || !m_importResults.contains(taskId))
        return;
    const auto result = m_importResults.value(taskId);
    if (action == "retry") {
        m_imports->addSources(result.failedSources, true);
    } else if (action == "new" || action == "duplicates") {
        auto query = baseCollectionQuery();
        if (action == "new") {
            if (result.importTaskId <= 0) return;
            query.text = QStringLiteral("import:%1").arg(result.importTaskId);
        } else {
            query.postIds = result.duplicateIds;
            query.restrictPostIds = true;
        }
        query.label = action == "new" ? tr("本次新导入") : tr("重复项");
        showCollection(query);
    }
}
void LibraryController::requestExportSelection()
{
    if (!m_ready || editing() || busy() || importing() || gridSelectedCount() == 0)
        return;
    m_exportRanges = m_gridSelection.ranges();
    m_exportQuery = m_query;
    m_exportBusy = true;
    emit stateChanged();
    emit exportDirectoryRequested();
}
void LibraryController::startExport(const QUrl &directory)
{
    if (!m_exportBusy || m_exportRunning)
        return;
    if (!directory.isLocalFile()) {
        cancelExportDialog();
        reportError(tr("请选择本地目录"));
        return;
    }
    m_exportRunning = true;
    m_worker->setExportCancelled(false);
    emit exportStarted();
    emit exportRequested(m_exportRanges, m_exportQuery, directory.toLocalFile());
}
void LibraryController::cancelExportDialog()
{
    if (!m_exportBusy || m_exportRunning)
        return;
    m_exportBusy = false;
    m_exportRanges.clear();
    m_exportQuery = {};
    emit stateChanged();
    pumpThumbnails();
}
void LibraryController::cancelExport()
{
    if (m_exportRunning)
        m_worker->setExportCancelled(true);
}
