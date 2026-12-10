#include "librarycontroller.h"
#include "libraryworker.h"

void LibraryController::initializeSelection()
{
    // Membership changes must notify bindings even when the selected count stays the same.
    connect(&m_gridSelection, &PostSelection::changed, this, &LibraryController::gridSelectionChanged);
    connect(&m_gridSelection, &PostSelection::changed, this, &LibraryController::selectionRestoreChanged);
    connect(&m_posts, &PostModel::cacheUpdated, this, &LibraryController::selectionRestoreChanged);
    connect(&m_gridSelection, &PostSelection::focusRequested, this, &LibraryController::focusGridRow);
    connect(this, &LibraryController::prepareDeletionRequested, m_worker, &LibraryWorker::prepareDeletion);
    connect(this, &LibraryController::deleteBatchRequested, m_worker, &LibraryWorker::deleteBatch);
    connect(m_worker, &LibraryWorker::deletionPrepared, this, [this](const PostSelectionSnapshot &plan) {
        if (!m_preparingDeletion)
            return;
        m_deletionPlan = plan;
        if (plan.count() == 0) {
            cancelDeletion();
            return;
        }
        if (plan.trashed.isEmpty())
            confirmDeletion();
        else
            emit deletionConfirmationRequested(plan.count(), int(plan.trashed.size()));
    });
    connect(m_worker, &LibraryWorker::deletionProgress, this, &LibraryController::deletionAdvanced);
    connect(m_worker, &LibraryWorker::deletionFinished, this, [this](int deleted, int failed, const QString &message) {
        m_mutating = false;
        m_preparingDeletion = false;
        m_deletionPlan = {};
        emit stateChanged();
        reloadCollection();
        if (deleted == 0 && failed == 0 && !message.isEmpty())
            reportError(message);
        else
            emit deletionCompleted(deleted, failed, message);
    });
}

void LibraryController::openPost(qint64 postId)
{
    if (m_posts.indexOfId(postId) < 0)
        return;
    selectPost(postId);
    showDetails();
}

void LibraryController::selectPost(qint64 postId)
{
    if (editing() || busy())
        return;
    if (!m_ready || m_posts.indexOfId(postId) < 0)
        return;
    if (m_editNextDetail) m_editReturnValid = false;
    m_editNextDetail = false;
    setActivePost(postId);
    m_gridSelection.single(selectedIndex());
}

void LibraryController::setActivePost(qint64 postId)
{
    if (!m_ready || m_posts.indexOfId(postId) < 0)
        return;
    if (postId == m_selectedPostId && (m_loadingPost || !m_selectedPost.isEmpty()))
        return;
    m_locating = false;
    m_selectedPostId = postId;
    m_selectedRow = m_posts.indexOfId(postId);
    m_pendingRow = -1;
    m_detailFallbackRow = -1;
    if (!m_detailView)
        m_gridPosts.revealRow(selectedIndex());
    m_selectedPost.clear();
    m_loadingPost = true;
    invalidatePostRequests();
    emit selectedPostChanged();
    emit selectionPositionChanged();
    emit postRequested(postId, m_postGeneration);
}

void LibraryController::showGrid()
{
    if (editing() || busy())
        return;
    if (m_editNextDetail) m_editReturnValid = false;
    m_editNextDetail = false;
    m_detailFallbackRow = -1;
    m_pendingEditReturnPage = 0;
    emit viewportRestoreCancelled();
    if (!m_detailView)
        return;
    m_gridPosts.revealRow(selectedIndex());
    if (selectedIndex() >= 0 && !m_gridSelection.contains(selectedIndex()))
        m_gridSelection.single(selectedIndex());
    m_detailView = false;
    emit viewChanged();
}

void LibraryController::showDetails()
{
    if (!fileEditing() && !m_preparingBatch) { m_pendingEditReturnPage = 0; emit viewportRestoreCancelled(); }
    if (m_detailView)
        return;
    m_detailView = true;
    emit viewChanged();
    reconcileSelection();
}

void LibraryController::moveSelection(int direction)
{
    if (editing() || busy() || m_locating || (direction != -1 && direction != 1))
        return;
    const int target = (m_pendingRow >= 0 ? m_pendingRow : m_selectedRow) + direction;
    if (m_selectedRow < 0 || target < 0 || target >= m_posts.totalCount())
        return;
    m_pendingRow = target;
    m_posts.ensureRow(target);
    const auto id = m_posts.idAt(target);
    if (id)
        selectPost(id);
}
void LibraryController::reconcileSelection()
{
    if (m_locating)
        return;
    if (m_detailView && !m_posts.loading() && !m_selectedPostId && !busy() && !fileEditing() && !m_preparingBatch) {
        if (m_posts.totalCount() == 0) {
            if (m_editNextDetail) m_editReturnValid = false;
            m_editNextDetail = false;
            m_detailFallbackRow = -1;
        } else {
            const int row = qBound(0, m_detailFallbackRow, m_posts.totalCount() - 1);
            m_posts.ensureRow(row);
            if (const auto id = m_posts.idAt(row)) {
                setActivePost(id);
                m_gridSelection.single(row);
            }
        }
    }
    if (!m_posts.loading() && m_pendingEditReturnPage > 0) {
        const int page = m_pendingEditReturnPage;
        m_pendingEditReturnPage = 0;
        if (m_selectedRow < 0) m_gridPosts.setPage(page);
    }
    if (m_selectedRow >= 0)
        m_posts.ensureRow(m_selectedRow);
    if (m_pendingRow >= 0) {
        const auto id = m_posts.idAt(m_pendingRow);
        if (id)
            selectPost(id);
    }
    if (m_pendingGridFocus >= 0 && m_posts.idAt(m_pendingGridFocus)) {
        const int focus = m_pendingGridFocus;
        m_pendingGridFocus = -1;
        focusGridRow(focus);
    }
    if (!m_detailView && m_selectedRow >= 0)
        m_gridPosts.revealRow(m_selectedRow);
    if (m_selectedRow >= 0 && m_gridSelection.count() == 0)
        m_gridSelection.single(m_selectedRow);
    if (m_editNextDetail && m_detailView && !m_loadingPost && !busy() && !importing()
        && !editing() && m_selectedPost.value("postId").toLongLong() == m_selectedPostId && m_selectedPostId > 0) {
        m_editNextDetail = false;
        beginEdit();
    }
    emit selectionPositionChanged();
}

void LibraryController::clearSelection()
{
    invalidatePostRequests();
    m_gridSelection.clear();
    m_pendingGridFocus = -1;
    m_selectedPostId = 0;
    m_selectedRow = -1;
    m_pendingRow = -1;
    m_detailFallbackRow = -1;
    if (m_editNextDetail) m_editReturnValid = false;
    m_editNextDetail = false;
    m_locating = false;
    m_loadingPost = false;
    m_selectedPost.clear();
    emit selectedPostChanged();
    emit selectionPositionChanged();
    QTimer::singleShot(0, this, &LibraryController::reconcileSelection);
}

void LibraryController::invalidatePostRequests() { m_worker->setPostGeneration(++m_postGeneration); }

void LibraryController::focusGridRow(int row)
{
    if (row < 0) {
        clearSelection();
        return;
    }
    const auto id = m_posts.idAt(row);
    if (id) {
        m_pendingGridFocus = -1;
        setActivePost(id);
    } else {
        m_pendingGridFocus = row;
        m_posts.ensureRow(row);
    }
}
void LibraryController::selectGridRow(int row, int modifiers)
{
    if (!m_ready || busy() || editing())
        return;
    m_gridSelection.choose(row, modifiers);
}
void LibraryController::prepareGridContext(int row)
{
    if (!m_ready || busy() || editing())
        return;
    m_gridSelection.context(row);
}
void LibraryController::selectGridPage()
{
    if (!m_ready || busy() || editing())
        return;
    m_gridSelection.all();
}
void LibraryController::clearGridSelection()
{
    if (busy() || editing())
        return;
    clearSelection();
}
void LibraryController::beginGridBox(bool additive)
{
    if (busy() || editing())
        return;
    m_gridSelection.beginBox(additive);
}
void LibraryController::updateGridBox(const QList<int> &rows)
{
    if (busy() || editing())
        return;
    m_gridSelection.box(rows);
}
void LibraryController::requestDeleteSelection()
{
    if (!m_ready || busy() || importing() || editing() || m_gridSelection.count() == 0)
        return;
    m_mutating = true;
    m_preparingDeletion = true;
    invalidatePostRequests();
    emit stateChanged();
    emit prepareDeletionRequested(m_gridSelection.ranges(), m_posts.generation());
}
void LibraryController::confirmDeletion()
{
    if (!m_preparingDeletion || m_deletionPlan.count() == 0)
        return;
    m_preparingDeletion = false;
    emit deletionStarted(m_deletionPlan.count());
    emit deleteBatchRequested(m_deletionPlan);
    m_deletionPlan = {};
}
void LibraryController::cancelDeletion()
{
    if (!m_preparingDeletion)
        return;
    m_preparingDeletion = false;
    m_mutating = false;
    m_deletionPlan = {};
    emit stateChanged();
    pumpThumbnails();
    if (m_loadingPost && m_selectedPostId)
        emit postRequested(m_selectedPostId, m_postGeneration);
}

bool LibraryController::canRestoreSelection() const
{
    if (!m_query.includeTrash) return false;
    for (const auto &range : m_gridSelection.ranges())
        for (int row = range.first; row <= range.second; ++row) {
            // Unloaded rows stay eligible; the worker resolves the full selection without loading media.
            if (!m_posts.idAt(row) || m_posts.data(m_posts.index(row), PostModel::TrashedRole).toBool()) return true;
        }
    return false;
}
void LibraryController::restoreSelection()
{
    if (!m_ready || busy() || importing() || editing() || !canRestoreSelection()) return;
    m_mutating = true;
    invalidatePostRequests();
    emit stateChanged();
    emit restoreSelectionRequested(m_gridSelection.ranges(), m_posts.generation());
}
