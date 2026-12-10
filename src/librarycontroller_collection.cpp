#include "librarycontroller.h"
#include "libraryworker.h"

void LibraryController::initializeCollection()
{
    connect(this, &LibraryController::postRequested, m_worker, &LibraryWorker::fetchPost);
    connect(m_worker, &LibraryWorker::postLoaded, this, [this](const PostDetails &post, int generation) {
        if (generation == m_postGeneration && post.id == m_selectedPostId) applyPost(post);
    });
    connect(m_worker, &LibraryWorker::postFailed, this, [this](const QString &message, int generation) {
        if (generation != m_postGeneration) return;
        m_loadingPost = false;
        emit selectedPostChanged();
        reportError(message);
    });
    connect(&m_posts, &PostModel::collectionReloaded, this, [this](int generation) {
        m_pendingGridFocus = -1;
        m_worker->setQueryGeneration(generation);
        emit collectionRequested(m_query, generation);
        m_thumbnailQueue.clear();
        m_thumbnailChecked.clear();
        m_locating = m_selectedPostId != 0;
        if (m_locating)
            emit locateRequested(m_selectedPostId, generation);
    });
    connect(this, &LibraryController::collectionRequested, m_worker, &LibraryWorker::setCollection);
    connect(this, &LibraryController::locateRequested, m_worker, &LibraryWorker::locatePost);
    connect(m_worker, &LibraryWorker::positionLoaded, this, [this](qint64 id, int row, int generation) {
        if (generation != m_posts.generation() || id != m_selectedPostId)
            return;
        m_locating = false;
        if (row < 0) {
            const int fallback = qMax(0, m_selectedRow);
            const bool editNext = m_editNextDetail;
            const bool editReturnValid = m_editReturnValid;
            clearSelection();
            if (m_detailView) {
                m_detailFallbackRow = fallback;
                m_editNextDetail = editNext;
                if (editNext) m_editReturnValid = editReturnValid;
            }
        } else {
            m_selectedRow = row;
            const bool finishEditReturn = m_editNextDetail;
            m_editNextDetail = false;
            if (finishEditReturn) returnFromEdit();
            m_posts.ensureRow(row);
            m_loadingPost = true;
            emit selectedPostChanged();
            emit postRequested(id, m_postGeneration);
            emit selectionPositionChanged();
        }
        reconcileSelection();
    });
    connect(this, &LibraryController::thumbnailRequested, m_worker, &LibraryWorker::ensureThumbnail);
    connect(m_worker, &LibraryWorker::thumbnailReady, this, [this](qint64 id, const QUrl &url) {
        m_posts.updateThumbnail(id, url);
        m_thumbnailInFlight = 0;
        pumpThumbnails();
    });
    connect(&m_posts, &PostModel::cacheUpdated, this, &LibraryController::reconcileSelection);
    connect(this, &LibraryController::stateChanged, this, &LibraryController::reconcileSelection);
    connect(this, &LibraryController::editChanged, this, &LibraryController::reconcileSelection);
    connect(&m_gridPosts, &PostPageModel::pageChanged, this, [this] {
        m_gridSelection.setPage(m_gridPosts.firstSourceRow(), m_gridPosts.rowCount());
        reconcileSelection();
        emit gridPageChanged();
    });
    connect(&m_posts, &PostModel::pageRequested, m_worker, &LibraryWorker::fetchPage);
    connect(m_worker, &LibraryWorker::pageLoaded, &m_posts, &PostModel::applyPage);
    connect(&m_posts, &PostModel::totalCountChanged, this, &LibraryController::postCountChanged);
    // Page completion runs after insertion and unlocks fetchMore before reconciliation.
    connect(&m_posts, &PostModel::totalCountChanged, this, &LibraryController::reconcileSelection);
    connect(&m_posts, &QAbstractItemModel::modelReset, this, &LibraryController::selectionPositionChanged);
    connect(m_worker, &LibraryWorker::pageFailed, this, [this](const QString &message, int generation) {
        if (generation != m_posts.generation())
            return;
        m_posts.failPage(generation);
        m_pendingEditReturnPage = 0; emit viewportRestoreCancelled();
        reportError(message);
    });
}

QAbstractItemModel *LibraryController::posts() { return &m_posts; }
QAbstractItemModel *LibraryController::gridPosts() { return &m_gridPosts; }
int LibraryController::gridPage() const { return m_gridPosts.pageNumber(); }
int LibraryController::gridPageCount() const { return m_gridPosts.pageCount(); }
int LibraryController::gridPageSize() const { return m_gridPosts.pageSize(); }

void LibraryController::setGridPageSize(int size)
{
    if (size < GridPreferences::MinimumPageSize || size > GridPreferences::MaximumPageSize)
        return;
    m_requestedGridPageSize = size;
    if (editing() || busy())
        return; // Apply after the current draft is saved or cancelled.
    m_gridPosts.setPageSize(size, selectedIndex());
}

void LibraryController::setGridPage(int page)
{
    if (!m_ready || editing() || busy() || page == gridPage() || page < 1 || page > gridPageCount())
        return;
    m_pendingEditReturnPage = 0; emit viewportRestoreCancelled();
    clearSelection();
    m_gridPosts.setPage(page);
}

int LibraryController::postCount() const { return m_posts.totalCount(); }
void LibraryController::reloadCollection()
{
    m_filterReloadPending = false;
    invalidatePostRequests();
    m_pendingRow = -1;
    if (m_selectedPostId) {
        m_loadingPost = true;
        emit selectedPostChanged();
    }
    m_posts.reload();
}
void LibraryController::search(const QString &text)
{
    if (!m_ready || editing() || busy())
        return;
    auto candidate = m_query;
    candidate.text = text;
    candidate.label.clear();
    candidate.tagIds.clear();
    candidate.tagNames.clear();
    candidate.restrictTagIds = false;
    candidate.refinement.clear();
    candidate.postIds.clear();
    candidate.restrictPostIds = false;
    showCollection(candidate, false);
}

bool LibraryController::showCollection(const CollectionQuery &candidate, bool grid)
{
    if (!m_ready || editing() || busy())
        return false;
    try {
        compileCollectionQuery(candidate);
    } catch (const std::exception &e) {
        reportError(QString::fromUtf8(e.what()));
        return false;
    }
    m_pendingEditReturnPage = 0; emit viewportRestoreCancelled();
    m_query = candidate;
    emit filterChanged();
    emit searchChanged();
    if (grid && m_detailView) {
        m_detailView = false;
        emit viewChanged();
    }
    clearSelection();
    reloadCollection();
    m_gridPosts.setPage(1);
    if (grid)
        emit collectionOpened();
    return true;
}
void LibraryController::viewTag(const QString &tag, qint64 tagId)
{
    if (tagId > 0) {
        openArtistCollection(tagId, tag);
        return;
    }
    auto query = baseCollectionQuery();
    query.text = quoteCollectionTag(tag);
    showCollection(query);
}
void LibraryController::refineTag(const QString &tag, bool exclude)
{
    auto query = m_query;
    const auto term = (exclude ? QStringLiteral("NOT ") : QString()) + quoteCollectionTag(tag);
    query.text = query.text.trimmed().isEmpty() ? term : '(' + query.text + ") AND " + term;
    if (query.restrictTagIds)
        query.refinement = query.refinement.isEmpty() ? term : '(' + query.refinement + ") AND " + term;
    showCollection(query);
}
void LibraryController::ensureThumbnail(qint64 id)
{
    if (!id || m_thumbnailChecked.contains(id) || m_thumbnailQueue.contains(id) || id == m_thumbnailInFlight || busy())
        return;
    if (m_thumbnailQueue.size() >= 64)
        m_thumbnailQueue.dequeue();
    m_thumbnailQueue.enqueue(id);
    pumpThumbnails();
}
void LibraryController::pumpThumbnails()
{
    if (m_thumbnailInFlight || m_thumbnailQueue.isEmpty() || busy())
        return;
    m_thumbnailInFlight = m_thumbnailQueue.dequeue();
    if (m_thumbnailChecked.size() >= 512)
        m_thumbnailChecked.clear();
    m_thumbnailChecked.insert(m_thumbnailInFlight);
    emit thumbnailRequested(m_thumbnailInFlight);
}
bool LibraryController::openArtistCollection(qint64 tagId, const QString &tag)
{
    return openArtistCollections({tagId}, {tag});
}
bool LibraryController::openArtistCollections(const QList<qint64> &tagIds, const QStringList &tags)
{
    if (importing() || tagIds.isEmpty())
        return false;
    auto query = baseCollectionQuery();
    query.tagIds = tagIds;
    query.tagNames = tags;
    query.restrictTagIds = true;
    QStringList terms;
    for (const auto &tag : tags)
        terms.append(quoteCollectionTag(tag));
    query.text = terms.join(QStringLiteral(" OR "));
    return showCollection(query);
}
