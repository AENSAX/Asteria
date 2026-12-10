#pragma once

#include <QObject>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Native tray integration only. Exit policy and confirmation stay with Main/UiFeedback.
class TrayController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit TrayController(QObject *parent = nullptr);
    Q_INVOKABLE bool hideWindow(QWindow *window);
    Q_INVOKABLE void restoreWindow(QWindow *window);
signals:
    void restoreRequested();
    void quitRequested();
private:
    QMenu m_menu;
    QSystemTrayIcon m_icon;
    bool m_restoreMaximized = false;
};
