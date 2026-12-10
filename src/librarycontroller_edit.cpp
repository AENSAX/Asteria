#include "librarycontroller.h"
#include "libraryworker.h"
#include "metadatatext.h"

namespace
{
QStringList difference(const QStringList &left, const QStringList &right)
{
    const QSet<QString> excluded(right.begin(), right.end());
    QStringList result;
    QSet<QString> seen;
    for (const auto &value : left)
        if (!excluded.contains(value) && !seen.contains(value)) {
            seen.insert(value);
            result.append(value);
        }
    return result;
}
} // namespace

void LibraryController::beginSelectionEdit()
{
    if (!m_ready || busy() || importing() || editing() || m_gridSelection.count() == 0)
        return;
    if (m_detailView || m_gridSelection.count() == 1) {
        beginEdit();
        return;
    }
    captureEditReturn();
    m_preparingBatch = true;
    m_mutating = true;
    emit stateChanged();
    emit prepareEditBatchRequested(m_gridSelection.ranges(), m_posts.generation(), ++m_editGeneration);
}

void LibraryController::saveBatchEdit()
{
    const auto tags = m_editTagsText == m_initialTagsText ? m_originalTags : MetadataText::splitTags(m_editTagsText);
    const auto sources = MetadataText::splitSources(m_editSourcesText);
    m_pendingPatch = {difference(tags, m_editBatch.tags), difference(m_editBatch.tags, tags),
                      difference(sources, m_editBatch.sources), difference(m_editBatch.sources, sources), m_editRating};
    QStringList messages;
    const auto count = m_editBatch.ids.size();
    if (!m_pendingPatch.removedTags.isEmpty())
        messages
            << tr("从%1个文件中删除标签？\n%2").arg(count).arg(m_pendingPatch.removedTags.join(QStringLiteral(", ")));
    if (!m_pendingPatch.addedTags.isEmpty())
        messages << tr("为%1个文件添加标签？\n%2").arg(count).arg(m_pendingPatch.addedTags.join(QStringLiteral(", ")));
    if (!m_pendingPatch.removedSources.isEmpty())
        messages << tr("从%1个文件中删除来源？\n%2").arg(count).arg(m_pendingPatch.removedSources.join('\n'));
    if (!m_pendingPatch.addedSources.isEmpty())
        messages << tr("为%1个文件添加来源？\n%2").arg(count).arg(m_pendingPatch.addedSources.join('\n'));
    if (!m_editRating.isEmpty())
        for (const auto &option : contentRatings()) {
            const auto entry = option.toMap();
            if (entry.value("value").toString() == m_editRating)
                messages << tr("将%1个文件的分级统一改为“%2”？").arg(count).arg(entry.value("label").toString());
        }
    if (messages.isEmpty()) {
        cancelEdit();
        return;
    }
    m_confirmingBatch = true;
    emit editChanged();
    emit batchEditConfirmationRequested(messages.join(QStringLiteral("\n\n")));
}

void LibraryController::confirmBatchEdit()
{
    if (!m_confirmingBatch || !batchEditing())
        return;
    m_confirmingBatch = false;
    m_savingEdits = true;
    invalidatePostRequests();
    emit editChanged();
    emit saveEditBatchRequested(m_editBatch.ids, m_pendingPatch, m_editGeneration);
}

void LibraryController::rejectBatchEdit()
{
    if (!m_confirmingBatch)
        return;
    m_confirmingBatch = false;
    m_pendingPatch = {};
    emit editChanged();
}

void LibraryController::initializeEditing()
{
    connect(this, &LibraryController::saveRequested, m_worker, &LibraryWorker::savePost);
    connect(m_worker, &LibraryWorker::postSaved, this, [this](const PostDetails &post) {
        if (!m_savingEdits || post.id != m_editPostId)
            return;
        m_posts.updateRating(post.id, post.rating);
        applyPost(post);
        const bool reload = !m_query.text.trimmed().isEmpty() || !matchesCollectionFilters(post, m_query);
        const bool orderChanged = m_query.sortOrder == "tag-count" && post.tags.size() != m_originalTags.size();
        // Resolve membership before returning to the origin or starting the next draft.
        m_editNextDetail = m_detailView && reload;
        if (m_editNextDetail) m_loadingPost = true;
        m_savingEdits = false;
        cancelEdit();
        if (reload || orderChanged) {
            reloadCollection();
        }
        emit metadataSaved();
    });
    connect(m_worker, &LibraryWorker::postSaveFailed, this, [this](qint64 postId, const QString &message) {
        if (!m_savingEdits || postId != m_editPostId)
            return;
        m_savingEdits = false;
        emit editChanged();
        reportError(message);
    });
    connect(this, &LibraryController::prepareEditBatchRequested, m_worker, &LibraryWorker::prepareEditBatch);
    connect(this, &LibraryController::saveEditBatchRequested, m_worker, &LibraryWorker::saveEditBatch);
    connect(m_worker, &LibraryWorker::editBatchPrepared, this, [this](const PostEditBatch &batch, int generation) {
        if (!m_preparingBatch || generation != m_editGeneration)
            return;
        m_preparingBatch = false;
        m_mutating = false;
        m_pendingGridFocus = -1;
        m_editBatch = batch;
        if (!batch.ids.contains(m_selectedPostId)) {
            // A selection can include rows whose model records have not arrived yet.
            m_selectedPostId = batch.ids.first();
            m_selectedRow = m_gridSelection.ranges().first().first;
            m_selectedPost.clear();
            m_loadingPost = true;
            invalidatePostRequests();
            emit selectedPostChanged();
            emit selectionPositionChanged();
            emit postRequested(m_selectedPostId, m_postGeneration);
        }
        m_editPostId = m_selectedPostId;
        m_originalTags = batch.tags;
        m_initialTagsText = batch.tags.join(QStringLiteral(", "));
        m_initialSourcesText = batch.sources.join('\n');
        m_editTagsText = m_initialTagsText;
        m_editSourcesText = m_initialSourcesText;
        m_initialRating.clear();
        m_editRating.clear();
        showDetails();
        emit stateChanged();
        emit editChanged();
        pumpThumbnails();
    });
    connect(m_worker, &LibraryWorker::editBatchSaved, this, [this](int generation) {
        if (!m_savingEdits || !batchEditing() || generation != m_editGeneration)
            return;
        const auto ids = m_editBatch.ids;
        const auto rating = m_pendingPatch.rating;
        const bool organizationChanges = (!m_query.includeTagged && !m_pendingPatch.addedTags.isEmpty())
                                      || (!m_query.includeUntagged && !m_pendingPatch.removedTags.isEmpty())
                                      || (!m_query.includeSourced && !m_pendingPatch.addedSources.isEmpty())
                                      || (!m_query.includeUnsourced && !m_pendingPatch.removedSources.isEmpty());
        const bool reload = organizationChanges || !m_query.text.trimmed().isEmpty()
            || (!rating.isEmpty() && !ContentRating::visible(rating, m_query.includeRated, m_query.includeUnrated, m_query.ratings));
        const bool orderChanged = m_query.sortOrder == "tag-count"
            && (!m_pendingPatch.addedTags.isEmpty() || !m_pendingPatch.removedTags.isEmpty());
        if (!rating.isEmpty())
            for (const auto id : ids)
                m_posts.updateRating(id, rating);
        m_savingEdits = false;
        m_editNextDetail = m_detailView && reload;
        if (m_editNextDetail) m_loadingPost = true;
        cancelEdit();
        if (reload || orderChanged) {
            reloadCollection();
        } else if (m_selectedPostId) {
            m_loadingPost = true;
            emit selectedPostChanged();
            emit postRequested(m_selectedPostId, m_postGeneration);
        }
        emit metadataSaved();
    });
    connect(m_worker, &LibraryWorker::editBatchFailed, this, [this](const QString &message, int generation) {
        if (generation != m_editGeneration || (!m_preparingBatch && !m_savingEdits))
            return;
        if (m_preparingBatch) {
            m_preparingBatch = false;
            m_mutating = false;
            m_editReturnValid = false;
            emit viewportRestoreCancelled();
            emit stateChanged();
            pumpThumbnails();
        }
        m_savingEdits = false;
        emit editChanged();
        reportError(message);
    });
}

void LibraryController::beginEdit()
{
    if (busy() || editing() || m_importing || m_loadingPost || !m_selectedPost.contains(QStringLiteral("postId")))
        return;
    if (!m_editReturnValid) captureEditReturn();
    m_editPostId = m_selectedPostId;
    m_originalTags = m_selectedPost.value(QStringLiteral("tags")).toStringList();
    m_initialTagsText = m_originalTags.join(QStringLiteral(", "));
    m_initialSourcesText = m_selectedPost.value(QStringLiteral("sources")).toStringList().join(QLatin1Char('\n'));
    m_editTagsText = m_initialTagsText;
    m_editSourcesText = m_initialSourcesText;
    m_initialRating = m_selectedPost.value(QStringLiteral("rating")).toString();
    m_editRating = m_initialRating;
    showDetails();
    emit editChanged();
}

void LibraryController::setEditTagsText(const QString &text)
{
    if (!fileEditing() || savingEdits() || m_editTagsText == text)
        return;
    m_editTagsText = text;
    emit editChanged();
}

void LibraryController::setEditSourcesText(const QString &text)
{
    if (!fileEditing() || savingEdits() || m_editSourcesText == text)
        return;
    m_editSourcesText = text;
    emit editChanged();
}

void LibraryController::setEditRating(const QString &rating)
{
    if (!fileEditing() || savingEdits() || m_editRating == rating || !ContentRating::isValid(rating))
        return;
    m_editRating = rating;
    emit editChanged();
}

void LibraryController::cycleEditRating(int direction)
{
    if (!fileEditing() || savingEdits() || (direction != 1 && direction != -1))
        return;
    const auto options = contentRatings();
    int selected = -1;
    for (int i = 0; i < options.size(); ++i)
        if (options[i].toMap().value("value").toString() == m_editRating)
            selected = i;
    const int count = int(options.size());
    const int next = selected < 0 ? (direction > 0 ? 0 : count - 1)
                                 : (selected + direction + count) % count;
    setEditRating(options[next].toMap().value("value").toString());
}

void LibraryController::cancelEdit()
{
    if (savingEdits())
        return;
    if (!fileEditing() && m_tags && m_tags->editing()) {
        m_tags->cancelEdit();
        return;
    }
    if (!fileEditing() && m_artists && m_artists->editing()) {
        m_artists->cancelEdit();
        return;
    }
    if (m_preparingBatch) {
        m_preparingBatch = false;
        m_mutating = false;
        emit stateChanged();
        pumpThumbnails();
    }
    const bool deferReturn = fileEditing() && m_editNextDetail;
    ++m_editGeneration;
    m_editBatch = {};
    m_pendingPatch = {};
    m_editPostId = 0;
    m_originalTags.clear();
    m_initialTagsText.clear();
    m_initialSourcesText.clear();
    m_editTagsText.clear();
    m_editSourcesText.clear();
    m_initialRating = ContentRating::Unrated;
    m_editRating = ContentRating::Unrated;
    setGridPageSize(m_requestedGridPageSize);
    if (deferReturn) {
        emit viewportRestoreCancelled();
    } else {
        m_editNextDetail = false;
        returnFromEdit();
    }
    emit editChanged();
}

void LibraryController::saveEdit()
{
    if (!fileEditing() || savingEdits())
        return;
    if (!editDirty()) {
        cancelEdit();
        return;
    }
    if (batchEditing()) {
        saveBatchEdit();
        return;
    }
    const auto tags = m_editTagsText == m_initialTagsText ? m_originalTags : MetadataText::splitTags(m_editTagsText);
    const auto sources = MetadataText::splitSources(m_editSourcesText);
    m_savingEdits = true;
    invalidatePostRequests(); // No queued pre-save result may overwrite saved metadata.
    emit editChanged();
    emit saveRequested(m_editPostId, tags, sources, m_editRating);
}

void LibraryController::captureEditReturn()
{
    m_editReturnValid = true;
    m_editReturnDetail = m_detailView;
    m_editReturnPage = gridPage();
    m_pendingEditReturnPage = 0;
    emit fileEditStarting();
}
void LibraryController::returnFromEdit()
{
    if (!m_editReturnValid) return;
    m_editReturnValid = false;
    m_pendingEditReturnPage = m_editReturnDetail ? 0 : m_editReturnPage;
    if (m_detailView != m_editReturnDetail) { m_detailView = m_editReturnDetail; emit viewChanged(); }
    QTimer::singleShot(0, this, &LibraryController::reconcileSelection);
    emit fileEditReturned();
}
