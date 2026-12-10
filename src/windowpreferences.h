#pragma once
#include <QMetaType>
#include <QSize>
#include <QRect>
#include <QList>
#include <optional>
struct WindowPreferences {
    QSize size{1280, 800};
    std::optional<QPoint> position;
    bool maximized = false;
    bool operator==(const WindowPreferences &) const = default;
};
Q_DECLARE_METATYPE(WindowPreferences)
QRect restoredWindowGeometry(const WindowPreferences &value, const QList<QRect> &workAreas,
                             const QSize &minimumSize, int fallbackScreen = 0);
