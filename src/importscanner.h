#pragma once
#include "importtypes.h"
#include "mediatransfertypes.h"
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QQueue>
#include <QVariantMap>
#include <atomic>

// Commands run serially in run(), including downloads' nested network event loop.
// No QObject file-operation slots can re-enter cache management during a download.
class ImportScanner : public QThread {
    Q_OBJECT
public:
    explicit ImportScanner(QObject *parent = nullptr);
    ~ImportScanner() override;
    void scan(const QList<ImportSource> &sources, int generation, bool reset);
    bool thumbnail(int row, int generation);
    void focus(int row, int generation);
    void seal(const QList<int> &rows, int generation);
    void thaw(int generation);
    void prepareDrag(int row, int generation, const QString &directory, int transferGeneration,
                     const TransferCancellation &cancel);
    void cancel();
signals:
    void discovered(const QList<ImportSource> &sources, int generation);
    void scanned(const QString &warning, int generation);
    void previewReady(int row, const QVariantMap &preview, const QString &error, int generation);
    void previewEvicted(int row, int generation);
    void sealed(const QList<ImportSource> &sources, int generation);
    void dragPrepared(const PreparedDrag &payload, const QString &error, int transferGeneration);
protected:
    void run() override;
private:
    struct Command {
        enum Kind { Scan, Thumbnail, Focus, Seal, Thaw, Drag } kind;
        int generation = 0, row = -1;
        bool reset = false;
        QList<ImportSource> sources;
        QList<int> rows;
        QString directory;
        int transferGeneration = 0;
        TransferCancellation cancel;
    };
    void push(Command command);
    QMutex m_mutex;
    QWaitCondition m_wake;
    QQueue<Command> m_commands;
    int m_activeRow = -1, m_activeGeneration = 0;
    bool m_activeThumbnail = false; // Protected by m_mutex, including command reservation.
    std::atomic_int m_generation{0};
    std::atomic_bool m_previewCancelled{false};
    std::atomic_int m_focusRow{-1};
};
