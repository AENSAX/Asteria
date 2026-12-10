#include "windowactions.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <QScreen>
#include <QInputMethod>

WindowActions::WindowActions(QObject *parent)
    : QObject(parent)
{
}

int WindowActions::dragThreshold() const
{
    return QGuiApplication::styleHints()->startDragDistance();
}

bool WindowActions::startMove(QWindow *window)
{
    return window && window->startSystemMove();
}

bool WindowActions::startResize(QWindow *window, int edges)
{
    return window && window->startSystemResize(Qt::Edges::fromInt(edges));
}

QRect WindowActions::availableGeometry(QWindow *window) const
{
    const auto *screen = window && window->screen() ? window->screen() : QGuiApplication::primaryScreen();
    return screen ? screen->availableGeometry() : QRect(0, 0, 1280, 800);
}

void WindowActions::commitInputMethod()
{
    QGuiApplication::inputMethod()->commit();
}
