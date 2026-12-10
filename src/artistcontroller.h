#pragma once
#include "artistmodel.h"
#include <QtQml/qqmlregistration.h>

class LibraryController;
class LibraryWorker;

class ArtistController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由收藏库创建")
    Q_PROPERTY(QAbstractItemModel* model READ model CONSTANT)
    Q_PROPERTY(QString searchText READ searchText WRITE search NOTIFY stateChanged)
    Q_PROPERTY(int count READ count NOTIFY stateChanged)
    Q_PROPERTY(qint64 selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(int selectedRow READ selectedRow NOTIFY selectionChanged)
    Q_PROPERTY(QString name READ name NOTIFY selectionChanged)
    Q_PROPERTY(int fileCount READ fileCount NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY stateChanged)
    Q_PROPERTY(bool loadingDirectory READ loadingDirectory NOTIFY stateChanged)
    Q_PROPERTY(bool loadingProfile READ loadingProfile NOTIFY stateChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY stateChanged)
    Q_PROPERTY(bool creating READ creating NOTIFY editChanged)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY stateChanged)
    Q_PROPERTY(QString draftName READ draftName WRITE setDraftName NOTIFY draftChanged)
    Q_PROPERTY(QString draftWorkTags READ draftWorkTags WRITE setDraftWorkTags NOTIFY draftChanged)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY stateChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY editChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY editChanged)
    Q_PROPERTY(QString draftStyles READ draftStyles WRITE setDraftStyles NOTIFY draftChanged)
    Q_PROPERTY(QString draftNote READ draftNote WRITE setDraftNote NOTIFY draftChanged)
    Q_PROPERTY(QVariantList homepageRows READ homepageRows NOTIFY homepageStructureChanged)
public:
    ArtistController(LibraryController *library,LibraryWorker *worker);
    QAbstractItemModel *model() { return &m_model; }
    QString searchText() const { return m_search; }
    int count() const { return m_model.rowCount(); }
    qint64 selectedId() const { return m_selected.id; }
    int selectedRow() const { return m_selectedRow; }
    QString name() const { return m_selected.name; }
    int fileCount() const { return m_selected.fileCount; }
    QVariantMap profile() const;
    bool loadingDirectory() const { return m_loadingDirectory; }
    bool loadingProfile() const { return m_loadingProfile; }
    bool failed() const { return m_failed; }
    bool creating() const { return m_creating; }
    bool canCreate() const;
    QString draftName() const { return m_draftName; }
    QString draftWorkTags() const { return m_draftWorkTags; }
    void setDraftName(const QString &text);
    void setDraftWorkTags(const QString &text);
    bool canEdit() const;
    bool editing() const { return m_editing; }
    bool saving() const { return m_saving || m_confirmingDeletion; }
    bool dirty() const { return m_dirty; }
    QString draftStyles() const { return m_draftStyles; }
    QString draftNote() const { return m_draftNote; }
    QVariantList homepageRows() const;
    void setDraftStyles(const QString &text);
    void setDraftNote(const QString &text);
    Q_INVOKABLE QString homepageValue(int row,const QString &key) const;
    Q_INVOKABLE void setHomepageValue(int row,const QString &key,const QString &value);
    Q_INVOKABLE void addHomepage();
    Q_INVOKABLE void removeHomepage(int row);
    Q_INVOKABLE void setActive(bool active);
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void selectRow(int row);
    Q_INVOKABLE void move(int direction);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void beginCreate();
    Q_INVOKABLE void beginEdit();
    Q_INVOKABLE void cancelEdit();
    Q_INVOKABLE void save();
    Q_INVOKABLE void viewCollection(qint64 tagId);
    Q_INVOKABLE void viewAllCollection();
    Q_INVOKABLE void requestDeletion();
    Q_INVOKABLE void confirmDeletion();
    Q_INVOKABLE void rejectDeletion();
    Q_INVOKABLE void openHomepage(int row);
    void invalidate();
    void invalidateTags();
signals:
    void stateChanged();
    void selectionChanged();
    void editChanged();
    void draftChanged();
    void homepageStructureChanged();
    void errorOccurred(const QString &message);
    void saved();
    void deletionConfirmationRequested(const QString &name);
    void deleteRequested(qint64 id, const QString &baseline, int generation);
    void deleted();
    void listRequested(const QString &text,int offset,qint64 preferredId,int generation);
    void detailRequested(qint64 id,int generation);
    void saveRequested(qint64 id,const QString &baseline,const ArtistDraft &draft,int generation);
private:
    void refresh();
    void select(const ArtistRecord &record,int row);
    void updateDirty();
    LibraryController *m_library;
    LibraryWorker *m_worker;
    ArtistModel m_model;
    QString m_search;
    ArtistRecord m_selected;
    ArtistProfile m_profile;
    int m_selectedRow=-1,m_pendingRow=-1,m_detailGeneration=0,m_editGeneration=0;
    bool m_active=false,m_invalidated=true,m_loadingDirectory=false,m_loadingProfile=false,m_failed=false;
    bool m_confirmingDeletion=false;
    bool m_creating=false,m_editing=false,m_saving=false,m_dirty=false;
    QString m_draftName,m_draftWorkTags,m_draftStyles,m_draftNote;
    QVariantList m_draftHomepages;
};
