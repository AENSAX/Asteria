#include "librarycontroller.h"
#include "libraryworker.h"
#include <QRandomGenerator>
#include <limits>

void LibraryController::initializeOrdering()
{
    connect(this, &LibraryController::movePostRequested, m_worker, &LibraryWorker::movePost);
    connect(m_worker, &LibraryWorker::postMoved, this, [this](const QString &error, int operation) {
        if (!m_sortSaving || operation != m_sortOperation) return;
        m_sortSaving = false; m_mutating = false;
        emit stateChanged();
        if (!error.isEmpty()) reportError(error);
        else reloadCollection();
        pumpThumbnails();
    });
    connect(this, &LibraryController::editChanged, this, [this] { if (editing()) setOrdering(false); });
    connect(this, &LibraryController::importStarted, this, [this] { setOrdering(false); });
}
void LibraryController::setOrdering(bool enabled)
{
    if (enabled == m_ordering) return;
    if (enabled) {
        if (!ready() || busy() || editing() || importing()) return;
        // Choosing an order is persistent; enabling drag is a separate, temporary action.
        if (postSortOrder() != "manual") setPostSortOrder(QStringLiteral("manual"));
    }
    m_ordering = enabled;
    emit orderingChanged();
}
void LibraryController::setPostSortOrder(const QString &order)
{
    if (!ready() || busy() || editing() || importing()
        || !isCollectionSortOrder(order)) return;
    CollectionFilters next = m_query;
    next.sortOrder = order;
    if (order == "random") {
        do { next.randomSeed = QRandomGenerator::global()->bounded(1,std::numeric_limits<int>::max()); }
        while (next.randomSeed == m_query.randomSeed);
    }
    setOrdering(false);
    changeFilters(next);
}
void LibraryController::movePost(qint64 id, qint64 target, bool after)
{
    if (!m_ordering || !ready() || busy() || editing() || importing() || id == target) return;
    if (id <= 0 || target <= 0) return;
    m_sortSaving = true; m_mutating = true;
    emit stateChanged();
    emit movePostRequested(id, target, after, m_query, m_posts.generation(), ++m_sortOperation);
}
