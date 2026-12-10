#include "tagcontroller.h"
#include "librarycontroller.h"
#include "libraryworker.h"

TagController::TagController(LibraryController *library, LibraryWorker *worker)
    : QObject(library), m_library(library), m_worker(worker)
{
    m_searchDelay.setSingleShot(true); m_searchDelay.setInterval(150);
    connect(&m_searchDelay, &QTimer::timeout, this, [this] { refresh(false); });
    connect(this, &TagController::pageRequested, worker, &LibraryWorker::fetchTagPage);
    connect(this, &TagController::snapshotRequested, worker, &LibraryWorker::fetchTagSnapshot);
    connect(this, &TagController::renameRequested, worker, &LibraryWorker::renameTag);
    connect(this, &TagController::deleteRequested, worker, &LibraryWorker::deleteTag);
    connect(worker, &LibraryWorker::tagPageLoaded, this, [this](const TagPage &page, int generation) {
        if (generation != m_listGeneration) return;
        m_loading = false; m_failed = false; m_namespaces = page.namespaces;
        bool categoryExists = m_query.namespaceId < 0;
        for (const auto &value : m_namespaces) if (value.toMap().value("id").toLongLong() == m_query.namespaceId) categoryExists = true;
        if (!categoryExists) { m_query.namespaceId = -1; m_query.page = 1; refresh(false); return; }
        const int previousPage = m_query.page;
        m_query.page = page.page; m_total = page.total; m_model.apply(page.records);
        int row = m_model.indexOf(m_selected.id);
        if (row < 0) row = page.page < previousPage ? m_model.rowCount() - 1
            : qBound(0, m_fallbackRow, qMax(0, m_model.rowCount() - 1));
        select(m_model.at(row));
        emit stateChanged();
    });
    connect(worker, &LibraryWorker::tagPageFailed, this, [this](const QString &message, int generation) {
        if (generation != m_listGeneration) return;
        m_loading = false; m_failed = true; m_invalidated = true;
        emit stateChanged(); emit errorOccurred(message);
    });
    connect(worker, &LibraryWorker::tagSnapshotLoaded, this, [this](const TagSnapshot &snapshot, int generation) {
        if (generation != m_detailGeneration || snapshot.tag.id != m_selected.id) return;
        m_snapshot = snapshot; m_selected = snapshot.tag; m_loadingSelection = false;
        if (m_preparing) {
            m_preparing = false;
            if (m_action == "rename") {
                m_editing = true; m_draftNamespace = snapshot.tag.nameSpace; m_draftName = snapshot.tag.name;
                emit editChanged();
            } else {
                m_confirming = true;
                emit deletionConfirmationRequested(tr("删除标签“%1”？\n将从 %2 个正常文件、%3 个回收站文件中移除此标签，并解除 %4 个画师关联。\n文件及画师资料会保留。删除无法撤销。")
                    .arg(snapshot.tag.fullName()).arg(snapshot.tag.fileCount).arg(snapshot.tag.trashCount).arg(snapshot.artistCount));
            }
        }
        emit selectionChanged(); emit stateChanged();
    });
    connect(worker, &LibraryWorker::tagSnapshotFailed, this, [this](const QString &message, int generation) {
        if (generation != m_detailGeneration) return;
        m_loadingSelection = false; m_preparing = false; m_snapshot = {};
        m_failed = true; m_invalidated = true;
        emit selectionChanged(); emit stateChanged(); emit errorOccurred(message);
    });
    connect(worker, &LibraryWorker::tagMutated, this, [this](qint64 id, const QString &name, bool deleted, int generation) {
        if (!m_saving || generation != m_actionGeneration || id != m_snapshot.tag.id) return;
        m_fallbackRow = qMax(0, selectedRow());
        m_saving = false; m_editing = false; m_action.clear(); m_draftNamespace.clear(); m_draftName.clear();
        m_worker->setTagDetailGeneration(++m_detailGeneration);
        m_snapshot = {};
        if (deleted) m_selected = {};
        // Invalidate shared state before releasing the global edit lock to observers.
        emit mutated(id, name, deleted);
        emit editChanged(); emit selectionChanged(); emit stateChanged();
        m_invalidated = true;
        if (m_active) refresh();
    });
    connect(worker, &LibraryWorker::tagMutationFailed, this, [this](const QString &message, int generation) {
        if (!m_saving || generation != m_actionGeneration) return;
        m_saving = false; m_action.clear(); emit editChanged(); emit stateChanged(); emit errorOccurred(message);
    });
    const auto resume = [this] {
        emit stateChanged();
        if (m_active && m_invalidated && !m_failed && canBrowse())
            QTimer::singleShot(0, this, [this] { if (m_active && m_invalidated && !m_failed && canBrowse()) refresh(); });
    };
    connect(library, &LibraryController::stateChanged, this, resume);
    connect(library, &LibraryController::editChanged, this, resume);
    connect(library, &LibraryController::metadataSaved, this, &TagController::invalidate);
    connect(library, &LibraryController::importCompleted, this, &TagController::invalidate);
    connect(library, &LibraryController::deletionCompleted, this, &TagController::invalidate);
    connect(library, &LibraryController::mutationCompleted, this, &TagController::invalidate);
    connect(library->artists(), &ArtistController::saved, this, &TagController::invalidate);
    connect(library->artists(), &ArtistController::deleted, this, &TagController::invalidate);
}
bool TagController::canBrowse() const
{
    return m_library->ready() && !m_library->busy() && !m_library->editing() && !m_library->importing();
}
bool TagController::canModify() const
{
    return canBrowse() && !m_loading && !m_failed && !m_loadingSelection && m_selected.id > 0 && m_snapshot.tag.id == m_selected.id;
}
QVariantMap TagController::selected() const
{
    if (!m_selected.id) return {};
    return {{"id", m_selected.id}, {"fullName", m_selected.fullName()}, {"namespace", m_selected.nameSpace},
        {"name", m_selected.name}, {"fileCount", m_selected.fileCount}, {"trashCount", m_selected.trashCount},
        {"artistCount", m_snapshot.tag.id == m_selected.id ? m_snapshot.artistCount : 0}};
}
void TagController::setActive(bool active)
{
    m_active = active;
    if (!active) {
        m_searchDelay.stop(); m_worker->setTagListGeneration(++m_listGeneration);
        if (m_loading) { m_loading = false; m_invalidated = true; emit stateChanged(); }
    } else if (m_invalidated && canBrowse()) refresh();
}
void TagController::invalidate()
{
    m_invalidated = true;
    m_worker->setTagListGeneration(++m_listGeneration);
    if (m_active && canBrowse()) refresh();
}
void TagController::refresh(bool preserve)
{
    if (!m_active || !canBrowse()) { m_invalidated = true; return; }
    m_searchDelay.stop(); m_invalidated = false; m_loading = true; m_failed = false;
    m_query.preferredId = preserve ? m_selected.id : 0;
    if (!preserve) { m_fallbackRow = 0; m_selected = {}; m_snapshot = {}; emit selectionChanged(); }
    m_worker->setTagListGeneration(++m_listGeneration);
    m_worker->setTagDetailGeneration(++m_detailGeneration);
    emit stateChanged(); emit pageRequested(m_query, m_listGeneration);
}
void TagController::select(const TagRecord &record)
{
    m_selected = record; m_snapshot = {}; m_loadingSelection = record.id > 0;
    m_worker->setTagDetailGeneration(++m_detailGeneration);
    emit selectionChanged(); emit stateChanged();
    if (record.id) emit snapshotRequested(record.id, m_detailGeneration, false);
}
void TagController::selectRow(int row)
{
    if (!canBrowse() || m_loading || row < 0 || row >= m_model.rowCount()) return;
    if (m_failed) { refresh(); return; }
    const auto record = m_model.at(row);
    if (record.id != m_selected.id) select(record);
}
void TagController::move(int delta)
{
    if (m_model.rowCount() > 0 && (delta == -1 || delta == 1))
        selectRow(qBound(0, selectedRow() + delta, m_model.rowCount() - 1));
}
void TagController::changedQuery() { m_query.page = 1; m_fallbackRow = 0; refresh(false); }
void TagController::search(const QString &text)
{
    if (!canBrowse() || text.size() > 4096 || m_query.text == text.trimmed()) return;
    m_query.text = text.trimmed(); m_query.page = 1; m_fallbackRow = 0; m_invalidated = true;
    m_worker->setTagListGeneration(++m_listGeneration); m_worker->setTagDetailGeneration(++m_detailGeneration);
    m_loading = true; m_failed = false; emit stateChanged();
    if (m_active) m_searchDelay.start();
}
void TagController::setNamespaceId(qint64 id) { if (canBrowse() && id >= -1 && id != m_query.namespaceId) { m_query.namespaceId = id; changedQuery(); } }
void TagController::setUnusedOnly(bool value) { if (canBrowse() && value != m_query.unusedOnly) { m_query.unusedOnly = value; changedQuery(); } }
void TagController::setSortOrder(const QString &value)
{
    if (canBrowse() && (value == "created" || value == "name" || value == "files") && value != m_query.order) { m_query.order = value; changedQuery(); }
}
void TagController::setPage(int page) { if (canBrowse() && page > 0 && page <= pageCount() && page != m_query.page) { m_query.page = page; refresh(false); } }
void TagController::retry() { if (canBrowse()) refresh(); }
void TagController::viewFiles(int row)
{
    if (!canBrowse() || m_loading || m_failed) return;
    const auto record = m_model.at(row); if (!record.id || record.fileCount == 0) return;
    selectRow(row); m_library->viewTag(record.fullName(), record.id);
}
void TagController::prepare(const QString &action)
{
    if (!canModify()) return;
    m_preparing = true; m_action = action;
    m_worker->setTagDetailGeneration(++m_detailGeneration);
    emit stateChanged(); emit snapshotRequested(m_selected.id, m_detailGeneration, true);
}
void TagController::beginRename() { prepare(QStringLiteral("rename")); }
void TagController::requestDeletion() { prepare(QStringLiteral("delete")); }
void TagController::setDraftNamespace(const QString &value) { if (m_editing && !m_saving && value != m_draftNamespace) { m_draftNamespace = value; emit editChanged(); } }
void TagController::setDraftName(const QString &value) { if (m_editing && !m_saving && value != m_draftName) { m_draftName = value; emit editChanged(); } }
void TagController::save()
{
    if (!m_editing || m_saving) return;
    if (!dirty()) { cancelEdit(); return; }
    m_saving = true; m_worker->setTagActionGeneration(++m_actionGeneration);
    emit editChanged(); emit stateChanged(); emit renameRequested(m_snapshot, m_draftNamespace, m_draftName, m_actionGeneration);
}
void TagController::cancelEdit()
{
    if (m_saving || m_confirming) return;
    m_worker->setTagDetailGeneration(++m_detailGeneration);
    m_worker->setTagActionGeneration(++m_actionGeneration);
    m_editing = false; m_preparing = false; m_action.clear(); m_draftName.clear(); m_draftNamespace.clear();
    emit editChanged(); emit stateChanged();
    if (m_active && m_invalidated && canBrowse()) refresh();
}
void TagController::confirmDeletion()
{
    if (!m_confirming) return;
    m_confirming = false; m_saving = true; m_worker->setTagActionGeneration(++m_actionGeneration);
    emit editChanged(); emit stateChanged(); emit deleteRequested(m_snapshot, m_actionGeneration);
}
void TagController::rejectDeletion()
{
    if (!m_confirming) return;
    m_confirming = false; m_action.clear(); emit stateChanged();
    if (m_active && m_invalidated && canBrowse()) refresh();
}
