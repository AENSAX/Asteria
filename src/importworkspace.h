#pragma once
#include "importscanner.h"
#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>
class LibraryController;

class ImportWorkspace : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由应用创建")
    Q_PROPERTY(QAbstractItemModel* files READ files CONSTANT)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int includedCount READ includedCount NOTIFY changed)
    Q_PROPERTY(bool picking READ picking NOTIFY changed)
    Q_PROPERTY(bool working READ working NOTIFY changed)
    Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool completed READ completed NOTIFY changed)
    Q_PROPERTY(bool canAdd READ canAdd NOTIFY changed)
    Q_PROPERTY(bool canStart READ canStart NOTIFY changed)
    Q_PROPERTY(bool canChoose READ canChoose NOTIFY changed)
    Q_PROPERTY(QString batchId READ batchId NOTIFY changed)
    Q_PROPERTY(int processed READ processed NOTIFY changed)
    Q_PROPERTY(int imported READ imported NOTIFY changed)
    Q_PROPERTY(int duplicates READ duplicates NOTIFY changed)
    Q_PROPERTY(int failed READ failed NOTIFY changed)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY changed)
    Q_PROPERTY(int visibleCount READ visibleCount NOTIFY changed)
    Q_PROPERTY(int previewRow READ previewRow NOTIFY previewChanged)
    Q_PROPERTY(int previewIndex READ previewIndex NOTIFY changed)
    Q_PROPERTY(QVariantMap preview READ preview NOTIFY previewChanged)
    Q_PROPERTY(bool previewIncluded READ previewIncluded NOTIFY changed)
    Q_PROPERTY(QString previewStatus READ previewStatus NOTIFY changed)
    Q_PROPERTY(bool previewHasError READ previewHasError NOTIFY previewChanged)
public:
    explicit ImportWorkspace(LibraryController *library);
    QAbstractItemModel *files() { return this; }
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int,QByteArray> roleNames() const override;
    int total() const { return int(m_entries.size()); }
    int includedCount() const { return m_included; }
    bool picking() const { return m_picking; }
    bool scanning() const { return m_phase == Phase::Scanning; }
    bool working() const { return scanning() || m_phase == Phase::Preparing; }
    bool running() const { return m_phase == Phase::Importing; }
    bool completed() const { return m_phase == Phase::Completed; }
    bool canAdd() const;
    bool canStart() const;
    bool canChoose() const;
    QString batchId() const { return m_batchId; }
    int processed() const { return m_processed; }
    int imported() const { return m_imported; }
    int duplicates() const { return m_duplicates; }
    int failed() const { return m_failed; }
    QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    int visibleCount() const { return int(m_visible.size()); }
    int previewRow() const { return m_preview; }
    int previewIndex() const;
    QVariantMap preview() const;
    bool previewIncluded() const;
    QString previewStatus() const;
    bool previewHasError() const;
    void addSources(const QList<ImportSource> &sources, bool autoStart = false);
    Q_INVOKABLE void add(const QList<QUrl> &urls);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void startPicking();
    Q_INVOKABLE void setAll(int mode); // 0 none, 1 all, 2 invert
    Q_INVOKABLE void toggle(int row);
    Q_INVOKABLE void start(bool all = false);
    Q_INVOKABLE void requestPreview(int row);
    Q_INVOKABLE void openPreview(int row);
    Q_INVOKABLE void closePreview();
    Q_INVOKABLE void setPreviewActive(bool active);
    Q_INVOKABLE void movePreview(int direction);
    Q_INVOKABLE void showError(int row);
    Q_INVOKABLE void startExternalDrag(int row);
    Q_INVOKABLE void endExternalDragGesture();
    void prepareDrag(int row,const QString &directory,int transferGeneration,const TransferCancellation &cancel);
    Q_INVOKABLE void retry(bool unprocessed = false);
    void allocated(qint64 id);
    void applyResults(const QList<ImportItemResult> &items);
    void finish(const ImportBatchResult &result);
    void shutdown();
signals:
    void changed();
    void previewChanged();
    void cleared();
    void opened();
    void warning(const QString &message);
    void errorRequested(const QString &message);
    void dragPrepared(const PreparedDrag &payload,const QString &error,int transferGeneration);
private:
    enum class Phase { Draft, Scanning, Preparing, Importing, Completed };
    enum Role { Row = Qt::UserRole+1, Thumbnail, Included, Status, PreviewError, HasError };
    struct Entry {
        ImportSource source;
        bool included = true;
        ImportStatus status = ImportStatus::Pending;
        QString previewError, importError;
        QVariantMap preview;
        bool hasError() const { return !previewError.isEmpty() || !importError.isEmpty(); }
    };
    bool accepts(const Entry &entry) const;
    void rebuild();
    void updateVisibility(int row);
    void reconcilePreview();
    void notifyRow(int row, const QList<int> &roles = {});
    LibraryController *m_library;
    ImportScanner m_scanner;
    QList<Entry> m_entries;
    QList<int> m_visible, m_positions, m_submitted;
    int m_generation = 0, m_included = 0, m_preview = -1;
    int m_processed = 0, m_imported = 0, m_duplicates = 0, m_failed = 0;
    Phase m_phase = Phase::Draft;
    bool m_picking = false, m_autoStart = false, m_previewActive = false;
    QString m_filter = "all", m_batchId;
};
