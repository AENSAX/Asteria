#include "librarycontroller.h"
#include "libraryworker.h"

#include <algorithm>

void LibraryController::initializeTags()
{
    connect(this, &LibraryController::namespacesRequested, m_worker, &LibraryWorker::fetchNamespaces);
    connect(m_worker, &LibraryWorker::namespacesLoaded, this, [this](const QStringList &names, int generation) {
        if (generation != m_namespaceGeneration || names == m_namespaceNames) return;
        m_namespaceNames = names;
        emit namespacesChanged();
    });
    connect(m_worker, &LibraryWorker::namespacesFailed, this, [this](const QString &message, int generation) {
        if (generation == m_namespaceGeneration) reportError(message);
    });
    const auto dictionaryChanged = [this] { refreshNamespaces(); refreshSidebarTags(); };
    connect(this, &LibraryController::metadataSaved, this, dictionaryChanged);
    connect(this, &LibraryController::importCompleted, this, dictionaryChanged);

    connect(this, &LibraryController::suggestionsRequested, m_worker, &LibraryWorker::suggestTags);
    connect(m_worker, &LibraryWorker::suggestionsLoaded, this, [this](const QStringList &tags, int generation) {
        if (generation != m_suggestionGeneration)
            return;
        m_suggestions = tags;
        emit suggestionsChanged();
    });

    m_sidebarTagsTimer.setSingleShot(true);
    m_sidebarTagsTimer.setInterval(80);
    connect(&m_sidebarTagsTimer, &QTimer::timeout, this, [this] {
        if (m_ready && !m_selectedPostId && m_sidebarTagLimit > 0)
            emit sidebarTagsRequested(m_sidebarTagLimit, m_sidebarTagsGeneration);
    });
    connect(this, &LibraryController::sidebarTagsRequested, m_worker, &LibraryWorker::fetchSidebarTags);
    connect(m_worker, &LibraryWorker::sidebarTagsLoaded, this, [this](const QStringList &tags, int generation) {
        if (generation != m_sidebarTagsGeneration || m_selectedPostId || m_sidebarTagLimit == 0) return;
        if (m_sidebarTags == tags) return;
        m_sidebarTags = tags;
        emit sidebarTagsChanged();
    });
    connect(m_worker, &LibraryWorker::sidebarTagsFailed, this, [this](const QString &message, int generation) {
        if (generation == m_sidebarTagsGeneration) reportError(message);
    });
    connect(this, &LibraryController::selectedPostChanged, this, &LibraryController::refreshSidebarTags);
}

void LibraryController::setSidebarTagLimit(int limit)
{
    limit = std::clamp(limit, 0, 1000);
    if (limit == m_sidebarTagLimit) return;
    m_sidebarTagLimit = limit;
    if (m_sidebarTags.size() > limit) {
        m_sidebarTags = m_sidebarTags.mid(0, limit);
        emit sidebarTagsChanged();
    }
    emit sidebarTagLimitChanged();
    refreshSidebarTags();
}

void LibraryController::refreshSidebarTags()
{
    m_worker->setSidebarTagsGeneration(++m_sidebarTagsGeneration);
    m_sidebarTagsTimer.stop();
    if (m_ready && !m_selectedPostId && m_sidebarTagLimit > 0)
        m_sidebarTagsTimer.start();
}

void LibraryController::refreshNamespaces()
{
    if (!m_ready) return;
    m_worker->setNamespaceGeneration(++m_namespaceGeneration);
    emit namespacesRequested(m_namespaceGeneration);
}

void LibraryController::suggestTags(const QString &prefix)
{
    m_worker->setSuggestionGeneration(++m_suggestionGeneration);
    m_suggestions.clear();
    emit suggestionsChanged();
    if (prefix.isEmpty() || !m_ready)
        return;
    emit suggestionsRequested(prefix, m_suggestionGeneration);
}

void LibraryController::tagMutated(qint64 id, const QString &name, bool deleted)
{
    if (m_query.restrictTagIds) {
        const int index = m_query.tagIds.indexOf(id);
        if (index >= 0) {
            if (deleted) { m_query.tagIds.removeAt(index); m_query.tagNames.removeAt(index); }
            else m_query.tagNames[index] = name;
            QStringList terms;
            for (const auto &tag : m_query.tagNames) terms.append(quoteCollectionTag(tag));
            const auto scope = terms.join(QStringLiteral(" OR "));
            // An emptied explicit scope stays empty; display the removed identity instead of a blank search.
            if (!terms.isEmpty()) m_query.text = m_query.refinement.isEmpty() ? scope : '(' + scope + ") AND " + m_query.refinement;
            emit searchChanged();
        }
    }
    suggestTags(QString());
    m_sidebarTags.clear(); emit sidebarTagsChanged();
    refreshNamespaces(); refreshSidebarTags();
    m_artists->invalidateTags();
    reloadCollection();
}
