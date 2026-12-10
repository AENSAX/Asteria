#pragma once
#include "tagpagemodel.h"
#include <QtQml/qqmlregistration.h>
#include <QTimer>

class LibraryController;
class LibraryWorker;
class TagController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由收藏库创建")
    Q_PROPERTY(QAbstractItemModel* model READ model CONSTANT)
    Q_PROPERTY(QString searchText READ searchText WRITE search NOTIFY stateChanged)
    Q_PROPERTY(qint64 namespaceId READ namespaceId WRITE setNamespaceId NOTIFY stateChanged)
    Q_PROPERTY(QVariantList namespaces READ namespaces NOTIFY stateChanged)
    Q_PROPERTY(bool unusedOnly READ unusedOnly WRITE setUnusedOnly NOTIFY stateChanged)
    Q_PROPERTY(QString sortOrder READ sortOrder WRITE setSortOrder NOTIFY stateChanged)
    Q_PROPERTY(int page READ page NOTIFY stateChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY stateChanged)
    Q_PROPERTY(int total READ total NOTIFY stateChanged)
    Q_PROPERTY(qint64 selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(int selectedRow READ selectedRow NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY stateChanged)
    Q_PROPERTY(bool canModify READ canModify NOTIFY stateChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY editChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY editChanged)
    Q_PROPERTY(QString draftNamespace READ draftNamespace WRITE setDraftNamespace NOTIFY editChanged)
    Q_PROPERTY(QString draftName READ draftName WRITE setDraftName NOTIFY editChanged)
public:
    TagController(LibraryController *library, LibraryWorker *worker);
    QAbstractItemModel *model() { return &m_model; }
    QString searchText() const { return m_query.text; }
    qint64 namespaceId() const { return m_query.namespaceId; }
    QVariantList namespaces() const { return m_namespaces; }
    bool unusedOnly() const { return m_query.unusedOnly; }
    QString sortOrder() const { return m_query.order; }
    int page() const { return m_query.page; }
    int pageCount() const { return qMax(1, (m_total + 99) / 100); }
    int total() const { return m_total; }
    qint64 selectedId() const { return m_selected.id; }
    int selectedRow() const { return m_model.indexOf(m_selected.id); }
    QVariantMap selected() const;
    bool loading() const { return m_loading; }
    bool failed() const { return m_failed; }
    bool canModify() const;
    bool editing() const { return m_editing; }
    bool saving() const { return m_saving; }
    bool dirty() const { return m_editing && (m_draftNamespace != m_snapshot.tag.nameSpace || m_draftName != m_snapshot.tag.name); }
    bool busy() const { return m_preparing || m_confirming || m_saving; }
    QString draftNamespace() const { return m_draftNamespace; }
    QString draftName() const { return m_draftName; }
    void setDraftNamespace(const QString &value);
    void setDraftName(const QString &value);
    void setNamespaceId(qint64 id);
    void setUnusedOnly(bool value);
    void setSortOrder(const QString &value);
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void setActive(bool active);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void setPage(int page);
    Q_INVOKABLE void selectRow(int row);
    Q_INVOKABLE void move(int delta);
    Q_INVOKABLE void viewFiles(int row);
    Q_INVOKABLE void beginRename();
    Q_INVOKABLE void save();
    Q_INVOKABLE void cancelEdit();
    Q_INVOKABLE void requestDeletion();
    Q_INVOKABLE void confirmDeletion();
    Q_INVOKABLE void rejectDeletion();
    void invalidate();
signals:
    void stateChanged();
    void selectionChanged();
    void editChanged();
    void errorOccurred(const QString &message);
    void deletionConfirmationRequested(const QString &message);
    void mutated(qint64 id, const QString &name, bool deleted);
    void pageRequested(const TagDirectoryQuery &query, int generation);
    void snapshotRequested(qint64 id, int generation, bool withBaseline);
    void renameRequested(const TagSnapshot &snapshot, const QString &nameSpace, const QString &name, int generation);
    void deleteRequested(const TagSnapshot &snapshot, int generation);
private:
    bool canBrowse() const;
    void refresh(bool preserve = true);
    void select(const TagRecord &record);
    void prepare(const QString &action);
    void changedQuery();
    LibraryController *m_library;
    LibraryWorker *m_worker;
    TagPageModel m_model;
    TagDirectoryQuery m_query;
    QVariantList m_namespaces;
    TagRecord m_selected;
    TagSnapshot m_snapshot;
    QString m_draftNamespace, m_draftName, m_action;
    int m_total = 0, m_fallbackRow = 0;
    int m_listGeneration = 0, m_detailGeneration = 0, m_actionGeneration = 0;
    bool m_active = false, m_invalidated = true, m_loading = false, m_failed = false, m_loadingSelection = false;
    bool m_editing = false, m_preparing = false, m_confirming = false, m_saving = false;
    QTimer m_searchDelay;
};
