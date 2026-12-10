#include "librarycontroller.h"
#include "libraryworker.h"
#include "importworkspace.h"
#include <QClipboard>
#include <QCoreApplication>
#include <QDrag>
#include <QGuiApplication>
#include <QMimeData>

void LibraryController::initializeTransfer()
{
    connect(this, &LibraryController::copyImageRequested, m_worker, &LibraryWorker::copyImage);
    connect(this, &LibraryController::dragRequested, m_worker, &LibraryWorker::prepareDrag);
    connect(this, &LibraryController::discardDragRequested, m_worker, &LibraryWorker::discardDrag);
    connect(m_worker, &LibraryWorker::transferProgress, this, &LibraryController::transferAdvanced);
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &LibraryController::cancelTransfer);
    connect(m_worker, &LibraryWorker::imageCopied, this, [this](const QImage &image, const QString &error, int generation) {
        if (generation != m_transferGeneration || m_transferKind != "copy") return;
        if (!error.isEmpty()) { finishTransfer(tr("复制失败"), "error", error); return; }
        if (m_transferCancelled || image.isNull()) { finishTransfer(tr("已取消复制"), "info"); return; }
        // Only the platform clipboard call runs here; decoding was completed in the worker.
        auto mime = new QMimeData;
        mime->setImageData(image);
        QGuiApplication::clipboard()->setMimeData(mime);
        finishTransfer(tr("已复制图片"), "success");
    });
    connect(m_worker, &LibraryWorker::dragPrepared, this, &LibraryController::completeDrag);
    connect(&m_posts, &PostModel::cacheUpdated, this, &LibraryController::prepareSelectionDrag);
    connect(&m_posts, &PostModel::collectionReloaded, this, &LibraryController::prepareSelectionDrag);
    connect(m_worker, &LibraryWorker::pageFailed, this, [this](const QString &message, int generation) {
        if (m_dragWaiting && generation == m_dragQueryGeneration)
            finishTransfer(tr("无法拖出文件"), "error", message);
    });
}
void LibraryController::completeDrag(const PreparedDrag &payload, const QString &error, int generation)
{
    if (generation != m_transferGeneration || m_transferKind != "drag") {
        if (!payload.directory.isEmpty()) emit discardDragRequested(payload.directory);
        return;
    }
    if (!error.isEmpty()) { finishTransfer(tr("无法拖出文件"), "error", error); return; }
    if (m_transferCancelled || payload.result.cancelled || !(QGuiApplication::mouseButtons() & Qt::LeftButton)) {
        if (!payload.directory.isEmpty()) emit discardDragRequested(payload.directory);
        finishTransfer(tr("已取消拖出"), "info"); return;
    }
    if (payload.urls.isEmpty()) { finishTransfer(tr("无法拖出文件"), "error", payload.result.errors.join('\n')); return; }
    auto mime = new QMimeData;
    mime->setUrls(payload.urls);
    // Windows Shell must treat the payload as copies even when Shift is held.
    mime->setData("application/x-qt-windows-mime;value=\"Preferred DropEffect\"", QByteArray::fromHex("01000000"));
    QDrag drag(this);
    drag.setMimeData(mime);
    m_nativeDrag = true;
    const auto action = drag.exec(Qt::CopyAction, Qt::CopyAction);
    m_nativeDrag = false;
    finishTransfer(action == Qt::CopyAction ? tr("已交给目标位置复制") : tr("已取消拖出"),
        payload.result.failed > 0 ? QStringLiteral("warning") : QStringLiteral("info"), payload.result.errors.join('\n'));
}

void LibraryController::copyImage()
{
    if (!m_ready || busy() || importing() || editing() || loadingPost() || !m_selectedPostId
        || gridSelectedCount() != 1 || !m_selectedPost.value("mimeType").toString().startsWith("image/")) return;
    m_transferKind = "copy"; m_transferCancelled = false;
    m_worker->setTransferCancelled(false); m_worker->setTransferGeneration(++m_transferGeneration);
    emit stateChanged(); emit transferStarted(tr("复制图片"));
    emit copyImageRequested(m_selectedPostId, m_transferGeneration);
}
bool LibraryController::beginDrag()
{
    if (!m_ready || transferring() || ordering()) return false;
    m_transferKind = "drag"; m_transferCancelled = false;
    m_dragCancellation = std::make_shared<std::atomic_bool>(false);
    m_worker->setTransferCancelled(false); m_worker->setTransferGeneration(++m_transferGeneration);
    emit stateChanged(); emit transferStarted(tr("准备拖出文件"));
    return true;
}
void LibraryController::startExternalDrag(qint64 id, bool useSelection)
{
    if (id <= 0 || !m_ready || transferring() || ordering()) return;
    const int row = m_posts.indexOfId(id);
    PostRanges ranges;
    if (useSelection && !m_detailView && !editing() && row >= 0) {
        if (!busy() && !importing()) m_gridSelection.context(row);
        if (m_gridSelection.contains(row)) ranges = m_gridSelection.ranges();
    }
    if (!beginDrag()) return;
    if (ranges.isEmpty()) { emit dragRequested({id}, m_transferGeneration); return; }
    m_dragRanges = ranges;
    m_dragQueryGeneration = m_posts.generation();
    m_dragWaiting = true;
    prepareSelectionDrag();
}
void LibraryController::prepareSelectionDrag()
{
    if (!m_dragWaiting || m_transferKind != "drag") return;
    if (m_posts.generation() != m_dragQueryGeneration) {
        finishTransfer(tr("文件列表已变化，请重新拖出"), "warning"); return;
    }
    QList<qint64> ids;
    bool loading = false;
    for (const auto &range : m_dragRanges) for (int row=range.first; row<=range.second; ++row) {
        const auto id = m_posts.idAt(row);
        if (id) ids.append(id);
        else { loading = true; m_posts.ensureRow(row); }
    }
    if (loading) return;
    m_dragWaiting = false;
    m_dragRanges.clear();
    emit dragRequested(ids, m_transferGeneration);
}
void LibraryController::startImportDrag(int row)
{
    if (!beginDrag()) return;
    m_imports->prepareDrag(row,m_transferRoot,m_transferGeneration,m_dragCancellation);
}
void LibraryController::endExternalDragGesture()
{
    if (m_transferKind == "drag" && !m_nativeDrag) cancelTransfer();
}
void LibraryController::cancelTransfer()
{
    if (!transferring()) return;
    m_transferCancelled = true; m_worker->setTransferCancelled(true);
    if (m_dragCancellation) m_dragCancellation->store(true);
    if (m_dragWaiting) { finishTransfer(tr("已取消拖出"), "info"); return; }
    if (m_nativeDrag) QDrag::cancel();
}
void LibraryController::finishTransfer(const QString &message, const QString &severity, const QString &details)
{
    m_dragWaiting = false; m_dragRanges.clear(); m_dragCancellation.reset();
    m_transferKind.clear(); m_transferCancelled = false;
    emit stateChanged(); pumpThumbnails();
    emit transferCompleted(message, severity, details);
}
