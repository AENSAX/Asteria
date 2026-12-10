#pragma once
#include "windowpreferences.h"
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QTimer>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

class LibraryWorker;
class WindowState : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由应用创建")
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
public:
    WindowState(QString path, LibraryWorker *worker, QObject *parent = nullptr);
    bool ready() const { return m_ready; }
    Q_INVOKABLE void attach(QWindow *window);
    void flush();
signals:
    void readyChanged();
    void errorOccurred(const QString &message);
    void loadRequested(const QString &path);
    void saveRequested(const QString &path, const WindowPreferences &value, int generation);
private:
    void restore();
    void remember();
    QString m_path;
    LibraryWorker *m_worker;
    QPointer<QWindow> m_window;
    WindowPreferences m_value;
    QTimer m_timer;
    int m_generation = 0;
    bool m_ready = false, m_restoring = false, m_pending = false;
};
