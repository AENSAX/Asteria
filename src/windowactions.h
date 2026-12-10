#pragma once

#include <QObject>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

// Qt 6.5 exposes these native operations to C++, but not to QML Window.
class WindowActions : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int dragThreshold READ dragThreshold CONSTANT)

public:
    explicit WindowActions(QObject *parent = nullptr);

    int dragThreshold() const;

    Q_INVOKABLE bool startMove(QWindow *window);
    Q_INVOKABLE bool startResize(QWindow *window, int edges);
    Q_INVOKABLE QRect availableGeometry(QWindow *window) const;
    Q_INVOKABLE void commitInputMethod();
};
