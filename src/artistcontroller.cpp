#include "artistcontroller.h"
#include "artistmetadata.h"
#include "metadatatext.h"
#include "librarycontroller.h"
#include "libraryworker.h"
#include <QDesktopServices>

namespace {
QStringList workTagNames(const ArtistProfile &profile)
{
    QStringList names;
    for(const auto &value:profile.workTags) names.append(value.toMap().value("name").toString());
    return names;
}
QStringList workTagValues(const QString &text,const ArtistProfile &profile,bool creating)
{
    const auto original=creating?QStringList{}:workTagNames(profile);
    if (!creating && text==original.join(QStringLiteral(", "))) return original;
    return MetadataText::splitTags(text);
}
}

ArtistController::ArtistController(LibraryController *library,LibraryWorker *worker)
    :QObject(library),m_library(library),m_worker(worker)
{
    connect(&m_model,&ArtistModel::pageRequested,this,[this](int offset,int generation) {
        m_worker->setArtistListGeneration(generation);
        emit listRequested(m_search,offset,m_selected.id,generation);
    });
    connect(this,&ArtistController::listRequested,worker,&LibraryWorker::fetchArtists);
    connect(this,&ArtistController::detailRequested,worker,&LibraryWorker::fetchArtist);
    connect(this,&ArtistController::saveRequested,worker,&LibraryWorker::saveArtist);
    connect(worker,&LibraryWorker::artistsLoaded,this,[this](const ArtistPage &page,int offset,int generation) {
        if (generation!=m_model.generation()) return;
        m_model.apply(page,offset,generation);
        if (offset==0 && m_loadingDirectory) {
            m_loadingDirectory=false;m_failed=false;
            if (m_editing) { emit stateChanged(); return; }
            if (page.preferredRow>=0) select(page.preferred,page.preferredRow);
            else if (!page.records.isEmpty()) select(page.records.first(),0);
            else select({},-1);
        } else if (m_pendingRow>=0) selectRow(m_pendingRow);
        emit stateChanged();
    });
    connect(worker,&LibraryWorker::artistsFailed,this,[this](const QString &message,int generation) {
        if (generation!=m_model.generation()) return;
        m_model.fail(generation);m_loadingDirectory=false;m_failed=true;m_invalidated=true;
        emit stateChanged();emit errorOccurred(message);
    });
    connect(worker,&LibraryWorker::artistLoaded,this,[this](const ArtistProfile &profile,int generation) {
        if (generation!=m_detailGeneration || profile.id!=m_selected.id || m_editing) return;
        m_profile=profile;m_selected.fileCount=profile.fileCount;m_selected.name=profile.name;
        m_loadingProfile=false;m_failed=false;
        emit selectionChanged();emit stateChanged();
    });
    connect(worker,&LibraryWorker::artistFailed,this,[this](qint64 id,const QString &message,int generation) {
        if (generation!=m_detailGeneration || id!=m_selected.id) return;
        m_loadingProfile=false;m_failed=true;
        emit stateChanged();emit errorOccurred(message);
    });
    connect(worker,&LibraryWorker::artistSaved,this,[this](const ArtistProfile &profile,int generation) {
        if (!m_saving || !m_editing || generation!=m_editGeneration || (!m_creating && profile.id!=m_selected.id)) return;
        if (m_creating) { m_search.clear(); m_selectedRow=-1; }
        m_creating=false;m_selected=profile;
        m_saving=false;m_profile=profile;m_invalidated=false;
        emit selectionChanged();
        cancelEdit();
        m_invalidated=true;
        if (m_active) refresh();
        emit saved();
    });
    connect(worker,&LibraryWorker::artistSaveFailed,this,[this](const QString &message,int generation) {
        if (!m_saving || generation!=m_editGeneration) return;
        m_saving=false;m_invalidated=true;emit editChanged();emit errorOccurred(message);
    });
    connect(this, &ArtistController::deleteRequested, worker, &LibraryWorker::deleteArtist);
    connect(worker, &LibraryWorker::artistDeleted, this, [this](qint64 id, int generation) {
        if (!m_saving || generation != m_editGeneration || id != m_selected.id) return;
        m_saving = false; m_selected = {}; m_profile = {}; m_selectedRow = -1;
        m_invalidated = true;
        cancelEdit();
        emit selectionChanged(); emit deleted();
    });
    connect(worker, &LibraryWorker::artistDeleteFailed, this, [this](const QString &message, int generation) {
        if (!m_saving || generation != m_editGeneration) return;
        m_saving = false; emit editChanged(); emit errorOccurred(message);
    });
    connect(library,&LibraryController::stateChanged,this,[this] {
        if (m_active && m_invalidated && m_library->ready() && !m_library->busy() && !m_editing) refresh();
        emit stateChanged();
    });
    connect(library,&LibraryController::editChanged,this,[this] { emit stateChanged(); });
    connect(library,&LibraryController::metadataSaved,this,&ArtistController::invalidate);
    connect(library,&LibraryController::importCompleted,this,&ArtistController::invalidate);
    connect(library,&LibraryController::deletionCompleted,this,&ArtistController::invalidate);
    connect(library,&LibraryController::mutationCompleted,this,&ArtistController::invalidate);
}
QVariantMap ArtistController::profile() const
{
    if (m_profile.id!=m_selected.id || !m_profile.id || m_loadingProfile || m_failed) return {};
    return {{"workTags",m_profile.workTags},{"styles",m_profile.styles},{"homepages",m_profile.homepages},{"note",m_profile.note}};
}
bool ArtistController::canCreate() const
{
    return m_library->ready() && !m_library->busy() && !m_library->importing() && !m_library->editing();
}
bool ArtistController::canEdit() const
{
    return m_library->ready() && !m_library->busy() && !m_library->importing() && !m_library->editing()
           && m_profile.id>0 && m_profile.id==m_selected.id && !m_loadingProfile && !m_loadingDirectory && !m_failed;
}
void ArtistController::setActive(bool active)
{
    m_active=active;
    if (active && m_invalidated && !m_editing && m_library->ready() && !m_library->busy()) refresh();
}
void ArtistController::invalidateTags()
{
    m_worker->setArtistDetailGeneration(++m_detailGeneration);
    m_profile = {};
    m_loadingProfile = m_selected.id > 0;
    emit stateChanged();
    invalidate();
}
void ArtistController::invalidate()
{
    m_invalidated=true;
    if (m_active && !m_editing && m_library->ready() && !m_library->busy()) refresh();
}
void ArtistController::refresh()
{
    if (m_editing || !m_library->ready()) return;
    m_invalidated=false;m_loadingDirectory=true;m_failed=false;m_pendingRow=-1;
    m_model.reload();emit stateChanged();
}
void ArtistController::search(const QString &text)
{
    if (m_editing || m_search==text) return;
    m_search=text;m_invalidated=true;
    if (m_library->ready() && !m_library->busy()) refresh();
    emit stateChanged();
}
void ArtistController::select(const ArtistRecord &record,int row)
{
    m_pendingRow=-1;m_selected=record;m_selectedRow=row;
    m_profile={};m_failed=false;m_loadingProfile=record.id>0;
    m_worker->setArtistDetailGeneration(++m_detailGeneration);
    emit selectionChanged();emit stateChanged();
    if (record.id) { m_model.ensureRow(row);emit detailRequested(record.id,m_detailGeneration); }
}
void ArtistController::selectRow(int row)
{
    if (m_editing || row<0 || row>=count() || m_loadingDirectory) return;
    const auto record=m_model.at(row);
    if (!record.id) {m_pendingRow=row;return;}
    if (record.id==m_selected.id && !m_failed) {m_pendingRow=-1;return;}
    select(record,row);
}
void ArtistController::move(int direction)
{
    if (count()==0 || (direction!=-1 && direction!=1)) return;
    selectRow(qBound(0,(m_pendingRow>=0?m_pendingRow:m_selectedRow)+direction,count()-1));
}
void ArtistController::retry() { if (!m_editing) refresh(); }
void ArtistController::beginCreate()
{
    if (!canCreate()) return;
    ++m_editGeneration;m_creating=true;m_editing=true;m_dirty=false;m_invalidated=true;m_pendingRow=-1;m_failed=false;
    m_worker->setArtistDetailGeneration(++m_detailGeneration);
    m_loadingProfile=false;
    m_draftName.clear();m_draftWorkTags.clear();m_draftStyles.clear();m_draftNote.clear();
    m_draftHomepages={QVariantMap{{"label",""},{"url",""}}};
    emit draftChanged();emit homepageStructureChanged();emit editChanged();emit stateChanged();
}
void ArtistController::beginEdit()
{
    if (!canEdit()) return;
    ++m_editGeneration;m_editing=true;m_dirty=false;
    m_draftName=m_profile.name; m_draftWorkTags=workTagNames(m_profile).join(QStringLiteral(", "));
    m_draftStyles=m_profile.styles.join(QStringLiteral(", "));m_draftNote=m_profile.note;m_draftHomepages=m_profile.homepages;
    if (m_draftHomepages.isEmpty()) m_draftHomepages.append(QVariantMap{{"label",""},{"url",""}});
    emit draftChanged();emit homepageStructureChanged();emit editChanged();emit stateChanged();
}
void ArtistController::cancelEdit()
{
    if (!m_editing || saving()) return;
    ++m_editGeneration;m_editing=false;m_creating=false;m_dirty=false;m_draftName.clear();m_draftWorkTags.clear();m_draftStyles.clear();m_draftNote.clear();m_draftHomepages.clear();
    emit editChanged();emit draftChanged();emit homepageStructureChanged();emit stateChanged();
    if (m_invalidated && m_active) refresh();
}
void ArtistController::updateDirty()
{
    try {
        const auto values=ArtistMetadata::normalize(m_draftStyles,m_draftHomepages,m_draftNote);
        const auto tags=workTagValues(m_draftWorkTags,m_profile,m_creating);
        m_dirty=m_creating ? !m_draftName.trimmed().isEmpty() || !tags.isEmpty() || !ArtistMetadata::empty(values)
            : m_draftName.trimmed()!=m_profile.name || tags!=workTagNames(m_profile) || !ArtistMetadata::equal(values,m_profile);
    } catch (const std::exception &) {m_dirty=true;}
    emit draftChanged();emit editChanged();
}
void ArtistController::setDraftName(const QString &text) { if(m_editing&&!saving()&&text!=m_draftName) {m_draftName=text;updateDirty();} }
void ArtistController::setDraftWorkTags(const QString &text) { if(m_editing&&!saving()&&text!=m_draftWorkTags) {m_draftWorkTags=text;updateDirty();} }
void ArtistController::setDraftStyles(const QString &text) { if(m_editing&&!saving()&&text!=m_draftStyles) {m_draftStyles=text;updateDirty();} }
void ArtistController::setDraftNote(const QString &text) { if(m_editing&&!saving()&&text!=m_draftNote) {m_draftNote=text;updateDirty();} }
QVariantList ArtistController::homepageRows() const { QVariantList result;for(int i=0;i<m_draftHomepages.size();++i) result.append(i);return result; }
QString ArtistController::homepageValue(int row,const QString &key) const { return row>=0&&row<m_draftHomepages.size()?m_draftHomepages[row].toMap().value(key).toString():QString(); }
void ArtistController::setHomepageValue(int row,const QString &key,const QString &value)
{
    if (!m_editing || saving() || row<0 || row>=m_draftHomepages.size() || (key!="label"&&key!="url")) return;
    auto data=m_draftHomepages[row].toMap();if(data.value(key).toString()==value) return;
    data.insert(key,value);m_draftHomepages[row]=data;updateDirty();
}
void ArtistController::addHomepage() { if(m_editing&&!saving()&&m_draftHomepages.size()<16) {m_draftHomepages.append(QVariantMap{{"label",""},{"url",""}});emit homepageStructureChanged();updateDirty();} }
void ArtistController::removeHomepage(int row) { if(m_editing&&!saving()&&row>=0&&row<m_draftHomepages.size()) {m_draftHomepages.removeAt(row);emit homepageStructureChanged();updateDirty();} }
void ArtistController::save()
{
    if (!m_editing || saving() || !m_dirty) return;
    m_saving=true;emit editChanged();
    const ArtistDraft draft{m_draftName,workTagValues(m_draftWorkTags,m_profile,m_creating),m_draftStyles,m_draftHomepages,m_draftNote};
    emit saveRequested(m_creating?0:m_selected.id,m_creating?QStringLiteral(""):m_profile.baseline,draft,m_editGeneration);
}
void ArtistController::viewCollection(qint64 tagId)
{
    if (m_library->editing() || m_library->busy() || m_library->importing() || m_loadingProfile || m_failed) return;
    for(const auto &value:m_profile.workTags) {
        const auto tag=value.toMap();
        if(tag.value("id").toLongLong()!=tagId || tag.value("fileCount").toInt()==0) continue;
        const auto name=tag.value("name").toString();
        m_library->openArtistCollection(tagId,name);
        return;
    }
}
void ArtistController::openHomepage(int row)
{
    if(m_library->editing() || m_profile.id!=m_selected.id || row<0 || row>=m_profile.homepages.size()) return;
    if(!QDesktopServices::openUrl(QUrl(m_profile.homepages[row].toMap().value("url").toString(),QUrl::StrictMode)))
        emit errorOccurred(tr("无法打开主页"));
}

void ArtistController::viewAllCollection()
{
    if (m_library->editing() || m_library->busy() || m_library->importing() || m_loadingProfile || m_failed || m_profile.fileCount == 0) return;
    QList<qint64> ids; QStringList names;
    for (const auto &value : m_profile.workTags) {
        const auto tag = value.toMap(); ids.append(tag.value("id").toLongLong()); names.append(tag.value("name").toString());
    }
    m_library->openArtistCollections(ids, names);
}
void ArtistController::requestDeletion()
{
    if (!m_editing || m_creating || saving() || m_profile.id != m_selected.id || !m_profile.id) return;
    m_confirmingDeletion = true;
    emit editChanged();
    emit deletionConfirmationRequested(m_profile.name);
}
void ArtistController::rejectDeletion()
{
    if (!m_confirmingDeletion) return;
    m_confirmingDeletion = false; emit editChanged();
}
void ArtistController::confirmDeletion()
{
    if (!m_confirmingDeletion) return;
    m_confirmingDeletion = false; m_saving = true;
    emit editChanged();
    emit deleteRequested(m_selected.id, m_profile.baseline, m_editGeneration);
}
