#include "importworkspace.h"
#include "librarycontroller.h"
#include "imagedrop.h"
#include <algorithm>
#include <limits>

ImportWorkspace::ImportWorkspace(LibraryController *library) : QAbstractListModel(library), m_library(library)
{
    connect(library, &LibraryController::stateChanged, this, &ImportWorkspace::changed);
    connect(library, &LibraryController::editChanged, this, &ImportWorkspace::changed);
    connect(&m_scanner,&ImportScanner::dragPrepared,this,&ImportWorkspace::dragPrepared);
    connect(&m_scanner, &ImportScanner::discovered, this, [this](const QList<ImportSource> &sources, int generation) {
        if (generation != m_generation || sources.isEmpty()) return;
        const bool visible = m_filter != "excluded";
        if (visible) beginInsertRows({}, rowCount(), rowCount()+int(sources.size())-1);
        for (const auto &source : sources) {
            m_positions.append(visible ? int(m_visible.size()) : -1);
            if (visible) m_visible.append(total());
            m_entries.append({source});
            ++m_included;
        }
        if (visible) endInsertRows();
        emit changed();
    });
    connect(&m_scanner, &ImportScanner::scanned, this, [this](const QString &warning, int generation) {
        if (generation != m_generation) return;
        m_phase = Phase::Draft;
        emit changed();
        if (!warning.isEmpty()) emit this->warning(warning);
        if (m_autoStart) { m_autoStart = false; start(true); }
    });
    connect(&m_scanner, &ImportScanner::previewReady, this,
        [this](int row, const QVariantMap &preview, const QString &error, int generation) {
            if (generation != m_generation || row < 0 || row >= total()) return;
            auto &entry = m_entries[row];
            entry.preview = preview;
            entry.previewError = error;
            notifyRow(row, {Thumbnail, PreviewError, HasError});
            if (row == m_preview) emit previewChanged();
        });
    connect(&m_scanner, &ImportScanner::previewEvicted, this, [this](int row, int generation) {
        if (generation != m_generation || row < 0 || row >= total()) return;
        m_entries[row].preview.clear();
        notifyRow(row, {Thumbnail});
        if (row == m_preview) emit previewChanged();
    });
    connect(&m_scanner, &ImportScanner::sealed, this, [this](const QList<ImportSource> &sources, int generation) {
        if (generation != m_generation || m_phase != Phase::Preparing) return;
        if (m_library->startImport(sources)) m_phase = Phase::Importing;
        else {
            m_phase = Phase::Draft;
            m_scanner.thaw(m_generation);
            emit warning(tr("请先完成当前编辑或任务，再开始导入"));
        }
        emit changed();
    });
}

int ImportWorkspace::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(m_visible.size()); }
QHash<int,QByteArray> ImportWorkspace::roleNames() const
{
    return {{Row,"candidateRow"}, {Thumbnail,"thumbnailUrl"}, {Included,"included"},
            {Status,"importStatus"}, {PreviewError,"previewFailed"}, {HasError,"hasError"}};
}
QVariant ImportWorkspace::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row()<0 || index.row()>=rowCount()) return {};
    const int row = m_visible[index.row()];
    const auto &entry = m_entries[row];
    switch (role) {
    case Row: return row;
    case Thumbnail: return entry.preview.value("thumbnailUrl", QUrl{});
    case Included: return entry.included;
    case Status: return importStatusKey(entry.status);
    case PreviewError: return !entry.previewError.isEmpty();
    case HasError: return entry.hasError();
    default: return {};
    }
}

bool ImportWorkspace::canAdd() const
{
    return m_library->ready() && !m_library->importing() && !m_library->busy() && !m_library->editing() && !working();
}
bool ImportWorkspace::canStart() const { return canAdd() && !completed() && m_included>0; }
bool ImportWorkspace::canChoose() const
{
    return m_library->ready() && !m_library->importing() && !m_library->busy() && !m_library->editing()
        && m_phase != Phase::Preparing && !completed();
}
bool ImportWorkspace::accepts(const Entry &entry) const
{
    return m_filter == "all" || (m_filter == "included" ? entry.included : !entry.included);
}
void ImportWorkspace::rebuild()
{
    beginResetModel();
    m_visible.clear();
    m_positions.fill(-1, total());
    for (int row=0; row<total(); ++row) if (accepts(m_entries[row])) {
        m_positions[row] = int(m_visible.size());
        m_visible.append(row);
    }
    endResetModel();
    reconcilePreview();
    emit changed();
}
void ImportWorkspace::updateVisibility(int row)
{
    const int position = m_positions[row];
    const bool visible = accepts(m_entries[row]);
    if (position >= 0 && !visible) {
        beginRemoveRows({}, position, position);
        m_visible.removeAt(position);
        m_positions[row] = -1;
        for (int i = position; i < visibleCount(); ++i) m_positions[m_visible[i]] = i;
        endRemoveRows();
    } else if (position < 0 && visible) {
        const int at = int(std::lower_bound(m_visible.cbegin(), m_visible.cend(), row) - m_visible.cbegin());
        beginInsertRows({}, at, at);
        m_visible.insert(at, row);
        for (int i = at; i < visibleCount(); ++i) m_positions[m_visible[i]] = i;
        endInsertRows();
    } else notifyRow(row, {Included});
    reconcilePreview();
}
int ImportWorkspace::previewIndex() const
{
    return m_preview >= 0 && m_preview < m_positions.size() ? m_positions[m_preview] : -1;
}
void ImportWorkspace::reconcilePreview()
{
    if (m_preview < 0 || previewIndex() >= 0) return;
    // Candidate IDs preserve discovery order, the same order used by the grid.
    const auto next = std::lower_bound(m_visible.cbegin(), m_visible.cend(), m_preview);
    m_preview = m_visible.isEmpty() ? -1 : next == m_visible.cend() ? m_visible.last() : *next;
    if (m_preview < 0) m_previewActive = false;
    m_scanner.focus(m_previewActive ? m_preview : -1, m_generation);
    emit previewChanged();
}
void ImportWorkspace::notifyRow(int row, const QList<int> &roles)
{
    const int position = row>=0 && row<m_positions.size() ? m_positions[row] : -1;
    if (position>=0) emit dataChanged(index(position), index(position), roles);
}
void ImportWorkspace::setFilter(const QString &filter)
{
    if (filter == m_filter || (filter != "all" && filter != "included" && filter != "excluded")) return;
    m_filter = filter;
    rebuild();
}
void ImportWorkspace::add(const QList<QUrl> &urls)
{
    QList<ImportSource> sources;
    sources.reserve(urls.size());
    for (const auto &url : urls) sources.append({url, {}, {}});
    addSources(sources);
}
void ImportWorkspace::addSources(const QList<ImportSource> &sources, bool autoStart)
{
    if (!canAdd() || sources.isEmpty()) return;
    if (autoStart && !completed() && total()>0) {
        emit warning(tr("请先完成或清空当前导入"));
        emit opened();
        return;
    }
    if (completed() || autoStart) clear();
    const bool reset = m_entries.isEmpty();
    if (reset) ++m_generation;
    m_phase = Phase::Scanning;
    m_autoStart = autoStart;
    emit changed();
    emit opened();
    m_scanner.scan(sources, m_generation, reset);
}
void ImportWorkspace::clear()
{
    if (running() || m_phase == Phase::Preparing || m_library->importing()) return;
    m_scanner.cancel();
    ++m_generation;
    const bool hadRows = rowCount()>0;
    if (hadRows) beginRemoveRows({}, 0, rowCount()-1);
    m_entries.clear(); m_visible.clear(); m_positions.clear();
    m_entries.squeeze(); m_visible.squeeze(); m_positions.squeeze();
    if (hadRows) endRemoveRows();
    m_submitted.clear();
    m_submitted.squeeze();
    m_included = 0; m_preview = -1;
    m_phase = Phase::Draft;
    m_picking = m_autoStart = m_previewActive = false;
    m_processed = m_imported = m_duplicates = m_failed = 0;
    m_batchId.clear(); m_filter = "all";
    emit cleared();
    emit changed();
    emit previewChanged();
    // Release QML image sources before the preview worker removes their cache.
    m_scanner.scan({}, m_generation, true);
}
void ImportWorkspace::startPicking()
{
    if (!canChoose() || total()==0) return;
    m_picking = true;
    emit changed();
}
void ImportWorkspace::setAll(int mode)
{
    if (!canChoose() || total()==0 || mode<0 || mode>2) return;
    m_included = 0;
    for (auto &entry : m_entries) {
        entry.included = mode==2 ? !entry.included : mode==1;
        if (entry.included) ++m_included;
    }
    if (m_filter == "all") {
        emit dataChanged(index(0), index(rowCount()-1), {Included});
        emit changed();
    } else rebuild();
}
void ImportWorkspace::toggle(int row)
{
    if (!canChoose() || row<0 || row>=total()) return;
    auto &entry = m_entries[row];
    entry.included = !entry.included;
    m_included += entry.included ? 1 : -1;
    updateVisibility(row);
    emit changed();
}
void ImportWorkspace::start(bool all)
{
    if (!canAdd() || completed() || total()==0) return;
    if (all && m_included != total()) setAll(1);
    if (!m_included) return;
    m_submitted.clear();
    m_submitted.reserve(m_included);
    for (int row=0; row<total(); ++row) if (m_entries[row].included) m_submitted.append(row);
    m_phase = Phase::Preparing;
    emit changed();
    m_scanner.seal(m_submitted, m_generation);
}
void ImportWorkspace::requestPreview(int row)
{
    if (row<0 || row>=total()
        || m_phase == Phase::Preparing || (m_previewActive && row != m_preview)) return;
    const auto &entry = m_entries[row];
    if (!entry.preview.isEmpty() || !entry.previewError.isEmpty()) return;
    if (running() && ImageDrop::isWebUrl(entry.source.url)) return;
    m_scanner.thumbnail(row, m_generation);
}
QVariantMap ImportWorkspace::preview() const
{
    return m_preview>=0 && m_preview<total() ? m_entries[m_preview].preview : QVariantMap{};
}
bool ImportWorkspace::previewIncluded() const { return m_preview>=0 && m_preview<total() && m_entries[m_preview].included; }
QString ImportWorkspace::previewStatus() const
{
    return m_preview>=0 && m_preview<total() ? importStatusKey(m_entries[m_preview].status) : QString{};
}
bool ImportWorkspace::previewHasError() const { return m_preview>=0 && m_preview<total() && m_entries[m_preview].hasError(); }
void ImportWorkspace::openPreview(int row)
{
    if (row<0 || row>=total() || m_positions[row]<0) return;
    m_preview = row;
    m_previewActive = true;
    m_scanner.focus(row, m_generation);
    emit previewChanged();
    emit changed();
}
void ImportWorkspace::closePreview()
{
    m_preview = -1;
    setPreviewActive(false);
    emit previewChanged();
    emit changed();
}
void ImportWorkspace::setPreviewActive(bool active)
{
    m_previewActive = active && m_preview>=0;
    m_scanner.focus(m_previewActive ? m_preview : -1, m_generation);
}
void ImportWorkspace::movePreview(int direction)
{
    const int position = previewIndex();
    if (position >= 0 && direction != 0)
        openPreview(m_visible[qBound(0, position + (direction < 0 ? -1 : 1), visibleCount()-1)]);
}
void ImportWorkspace::showError(int row)
{
    if (row<0 || row>=total()) return;
    const auto &entry = m_entries[row];
    QStringList errors;
    if (!entry.importError.isEmpty()) errors.append(entry.importError);
    if (!entry.previewError.isEmpty() && entry.previewError != entry.importError) errors.append(entry.previewError);
    if (!errors.isEmpty()) emit errorRequested(errors.join('\n'));
}
void ImportWorkspace::startExternalDrag(int row)
{
    if (row<0 || row>=total()) return;
    m_library->startImportDrag(row);
}
void ImportWorkspace::endExternalDragGesture() { m_library->endExternalDragGesture(); }
void ImportWorkspace::prepareDrag(int row,const QString &directory,int transferGeneration,const TransferCancellation &cancel)
{
    m_scanner.prepareDrag(row,m_generation,directory,transferGeneration,cancel);
}
void ImportWorkspace::retry(bool unprocessed)
{
    if (!completed() || !canAdd()) return;
    QList<ImportSource> sources;
    for (const auto &entry : m_entries)
        if (entry.status == (unprocessed ? ImportStatus::Unprocessed : ImportStatus::Failed)) sources.append(entry.source);
    addSources(sources, true);
}
void ImportWorkspace::allocated(qint64 id) { m_batchId = QString::number(id); emit changed(); }
void ImportWorkspace::applyResults(const QList<ImportItemResult> &items)
{
    if (!running()) return;
    int first = std::numeric_limits<int>::max(), last = -1;
    bool previewUpdated = false;
    for (const auto &item : items) {
        if (item.item<0 || item.item>=m_submitted.size()) continue;
        const int row = m_submitted[item.item];
        auto &entry = m_entries[row];
        if (entry.status != ImportStatus::Pending) continue;
        entry.status = item.status;
        entry.importError = item.error;
        ++m_processed;
        switch (item.status) {
        case ImportStatus::Added: ++m_imported; break;
        case ImportStatus::Duplicate: ++m_duplicates; break;
        case ImportStatus::Failed: ++m_failed; break;
        default: break;
        }
        const int position = m_positions[row];
        if (position>=0) { first = std::min(first, position); last = std::max(last, position); }
        previewUpdated |= row == m_preview;
    }
    if (last>=0) emit dataChanged(index(first), index(last), {Status, HasError});
    if (previewUpdated) emit previewChanged();
    emit changed();
}
void ImportWorkspace::finish(const ImportBatchResult &result)
{
    if (!running()) return;
    m_phase = Phase::Completed;
    m_imported = result.imported; m_duplicates = result.duplicates; m_failed = result.failed;
    bool updated = false;
    for (int row : m_submitted) if (m_entries[row].status == ImportStatus::Pending) {
        m_entries[row].status = ImportStatus::Unprocessed;
        updated = true;
    }
    if (updated && rowCount()>0) emit dataChanged(index(0), index(rowCount()-1), {Status});
    m_scanner.thaw(m_generation);
    emit changed();
    emit previewChanged();
}
void ImportWorkspace::shutdown() { m_scanner.cancel(); }
