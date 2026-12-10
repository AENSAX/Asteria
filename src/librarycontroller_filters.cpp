#include "librarycontroller.h"
#include "libraryworker.h"

void LibraryController::initializeFilters()
{
    connect(this, &LibraryController::filtersSaveRequested, m_worker, &LibraryWorker::saveFilters);
    connect(m_worker, &LibraryWorker::filtersSaved, this, [this](const CollectionFilters &filters, int generation) {
        m_savedFilters = filters;
        if (generation != m_filtersGeneration) return;
        m_filtersSaving = false;
        emit stateChanged();
    });
    connect(m_worker, &LibraryWorker::filtersSaveFailed, this, [this](const QString &message, int generation) {
        if (generation != m_filtersGeneration) return;
        m_filtersSaving = false;
        applyFilters(m_savedFilters);
        reportError(tr("无法保存浏览设置：%1").arg(message));
        emit stateChanged();
    });
    connect(this, &LibraryController::editChanged, this, &LibraryController::resumeFilterReload);
    connect(this, &LibraryController::stateChanged, this, &LibraryController::resumeFilterReload);
}

CollectionQuery LibraryController::baseCollectionQuery() const
{
    CollectionQuery query;
    static_cast<CollectionFilters &>(query) = m_query;
    return query;
}

QVariantList LibraryController::visibilityFilters() const
{
    QVariantList options;
    for (const auto &option : collectionVisibilityOptions())
        options.append(QVariantMap{{"value",QString::fromLatin1(option.key)},
            {"label",tr(option.label)},{"checked",m_query.*(option.member)}});
    return options;
}

void LibraryController::setVisibilityFilter(const QString &key, bool included)
{
    if (!m_ready || editing() || busy()) return;
    for (const auto &option : collectionVisibilityOptions()) {
        if (key != QLatin1String(option.key)) continue;
        CollectionFilters next = m_query;
        next.*(option.member) = included;
        changeFilters(next);
        return;
    }
}

void LibraryController::setRatingEnabled(const QString &rating, bool included)
{
    if (!m_ready || editing() || busy() || !ContentRating::grades().contains(rating)) return;
    CollectionFilters next = m_query;
    next.ratings.removeAll(rating);
    if (included) next.ratings.append(rating);
    next.ratings = ContentRating::ordered(next.ratings);
    changeFilters(next);
}

void LibraryController::changeFilters(const CollectionFilters &filters)
{
    if (static_cast<const CollectionFilters &>(m_query) == filters) return;
    m_worker->setFiltersGeneration(++m_filtersGeneration);
    m_filtersSaving = true;
    applyFilters(filters);
    emit stateChanged();
    emit filtersSaveRequested(filters, m_filtersGeneration);
}
void LibraryController::applyFilters(const CollectionFilters &filters)
{
    if (filters.sortOrder != "manual") setOrdering(false);
    static_cast<CollectionFilters &>(m_query) = filters;
    emit filterChanged();
    if (editing() || busy()) {
        m_filterReloadPending = true;
        return;
    }
    if (!m_detailView) clearSelection();
    m_gridPosts.setPage(1);
    reloadCollection();
}

void LibraryController::resumeFilterReload()
{
    if (!m_filterReloadPending || editing() || busy()) return;
    QTimer::singleShot(0, this, [this] {
        if (!m_filterReloadPending || editing() || busy()) return;
        if (!m_detailView) clearSelection();
        m_gridPosts.setPage(1);
        reloadCollection();
    });
}
