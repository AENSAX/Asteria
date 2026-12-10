#include "windowpreferences.h"

QRect restoredWindowGeometry(const WindowPreferences &value, const QList<QRect> &workAreas,
                             const QSize &minimumSize, int fallbackScreen)
{
    const auto areas = workAreas.isEmpty() ? QList<QRect>{QRect(0, 0, 1280, 800)} : workAreas;
    QRect area = areas[qBound(0, fallbackScreen, int(areas.size()) - 1)];
    qint64 largestOverlap = 0;
    if (value.position) {
        const QRect saved(*value.position, value.size);
        for (const auto &candidate : areas) {
            const auto intersection = saved.intersected(candidate);
            const auto overlap = qint64(qMax(0, intersection.width())) * qMax(0, intersection.height());
            if (overlap > largestOverlap) { largestOverlap = overlap; area = candidate; }
        }
    }
    const auto minimum = minimumSize.expandedTo(QSize(1, 1));
    const auto size = value.size.expandedTo(minimum).boundedTo(area.size()).expandedTo(minimum);
    QPoint position(area.x() + qMax(0, area.width() - size.width()) / 2,
                    area.y() + qMax(0, area.height() - size.height()) / 2);
    if (value.position && largestOverlap > 0) {
        position.setX(qBound(area.left(), value.position->x(), qMax(area.left(), area.right() - size.width() + 1)));
        position.setY(qBound(area.top(), value.position->y(), qMax(area.top(), area.bottom() - size.height() + 1)));
    }
    return QRect(position, size);
}
