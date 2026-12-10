#include "traycontroller.h"

#include <QApplication>

TrayController::TrayController(QObject *parent) : QObject(parent)
{
    m_menu.addAction(tr("显示 Asteria"), this, &TrayController::restoreRequested);
    m_menu.addSeparator();
    m_menu.addAction(tr("退出"), this, &TrayController::quitRequested);
    m_icon.setIcon(QApplication::windowIcon());
    m_icon.setToolTip(QApplication::applicationName());
    m_icon.setContextMenu(&m_menu);
    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            emit restoreRequested();
    });
    // Qt also adds a visible icon when Explorer/the tray becomes available later.
    m_icon.show();
}

bool TrayController::hideWindow(QWindow *window)
{
    if (!window) return false;
    m_restoreMaximized = window->windowState() == Qt::WindowMaximized;
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return false;
    window->hide();
    return true;
}

void TrayController::restoreWindow(QWindow *window)
{
    if (!window) return;
    if (m_restoreMaximized || window->windowState() == Qt::WindowMaximized)
        window->showMaximized();
    else
        window->showNormal();
    m_restoreMaximized = false;
    window->raise();
    window->requestActivate();
}
