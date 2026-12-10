pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: frame

    signal resizeRequested(int edges)

    // The thin hit zones do not overlap navigation or the blank content area.
    readonly property int grip: 5
    readonly property int corner: 12

    Repeater {
        model: [Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge,
                Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge,
                Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge]

        MouseArea {
            required property int modelData
            readonly property bool atLeft: (modelData & Qt.LeftEdge) !== 0
            readonly property bool atRight: (modelData & Qt.RightEdge) !== 0
            readonly property bool atTop: (modelData & Qt.TopEdge) !== 0
            readonly property bool atBottom: (modelData & Qt.BottomEdge) !== 0
            readonly property bool isCorner: (atLeft || atRight) && (atTop || atBottom)

            x: atLeft ? 0 : atRight ? frame.width - width : frame.corner
            y: atTop ? 0 : atBottom ? frame.height - height : frame.corner
            width: isCorner ? frame.corner : (atLeft || atRight) ? frame.grip
                                                                     : frame.width - 2 * frame.corner
            height: isCorner ? frame.corner : (atTop || atBottom) ? frame.grip
                                                                     : frame.height - 2 * frame.corner
            cursorShape: isCorner ? ((atLeft && atTop) || (atRight && atBottom)
                                    ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor)
                                  : (atLeft || atRight) ? Qt.SizeHorCursor : Qt.SizeVerCursor
            onPressed: frame.resizeRequested(modelData)
        }
    }
}
