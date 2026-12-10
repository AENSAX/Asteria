import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import Asteria

AbstractButton {
    id: tile
    required property double postId
    required property string fileName
    required property url thumbnailUrl
    required property string rating
    property bool selected: false
    property bool dragEnabled: false
    signal externalDragRequested()
    signal externalDragReleased()
    required property bool trashed
    property bool showTrashStatus: false
    signal selectionRequested(int modifiers)
    signal contextRequested(real x, real y)
    signal thumbnailNeeded()
    function requestThumbnail(): void {
        if (visible && postId > 0 && thumbnail.status === Image.Error) thumbnailNeeded()
    }
    readonly property rect imageBounds: Qt.rect(thumbnail.x + (thumbnail.width - thumbnail.paintedWidth) / 2,
                                               thumbnail.y + (thumbnail.height - thumbnail.paintedHeight) / 2,
                                               thumbnail.paintedWidth, thumbnail.paintedHeight)
    readonly property bool thumbnailReady: thumbnail.status === Image.Ready
                                          && imageBounds.width > 0 && imageBounds.height > 0
    readonly property color ratingColor: Theme.ratingColor(rating)
    readonly property int decodeEdge: Math.min(640, Math.ceil(Math.max(1, Math.max(width - 12, height - 12))
                                                             * Math.max(1, Screen.devicePixelRatio)))
    Accessible.role: Accessible.ListItem
    Accessible.name: fileName
    Accessible.selected: selected
    focusPolicy: Qt.StrongFocus
    Keys.onReturnPressed: doubleClicked()
    Keys.onEnterPressed: doubleClicked()

    background: Rectangle {
        color: "transparent"
        border.width: tile.visualFocus && !tile.selected ? 1 : 0
        border.color: Theme.focus
    }
    Image {
        id: thumbnail
        objectName: "thumbnailImage"
        anchors.centerIn: parent
        width: Math.max(1, tile.width - 12)
        height: Math.max(1, tile.height - 12)
        source: tile.visible ? tile.thumbnailUrl : ""
        sourceSize.width: tile.decodeEdge
        sourceSize.height: tile.decodeEdge
        onStatusChanged: if (status === Image.Error) tile.requestThumbnail()
        asynchronous: true
        fillMode: Image.PreserveAspectFit
    }
    Rectangle {
        objectName: "trashOverlay"
        x: tile.imageBounds.x
        y: tile.imageBounds.y
        width: tile.imageBounds.width
        height: tile.imageBounds.height
        color: Theme.trashOverlay
        opacity: Theme.trashOverlayOpacity
        visible: tile.trashed && tile.thumbnailReady
    }
    Rectangle {
        id: ratingFrame
        objectName: "thumbnailRatingFrame"
        x: tile.imageBounds.x
        y: tile.imageBounds.y
        width: tile.imageBounds.width
        height: tile.imageBounds.height
        color: "transparent"
        border.width: Theme.thumbnailFrameWidth
        border.color: tile.ratingColor
        visible: tile.thumbnailReady
    }
    Rectangle {
        objectName: "thumbnailSelectionFrame"
        anchors.fill: ratingFrame
        anchors.margins: -(Theme.thumbnailFrameWidth + Theme.thumbnailSelectionGap)
        color: "transparent"
        border.width: Theme.thumbnailFrameWidth
        border.color: Theme.thumbnailSelection
        visible: tile.selected && tile.thumbnailReady
    }
    UiText {
        anchors.centerIn: parent
        visible: thumbnail.status === Image.Error || thumbnail.status === Image.Null
        text: tile.postId > 0 ? qsTr("不可用") : qsTr("加载中")
        color: Theme.mutedText
    }
    TrashBadge {
        objectName: "trashStatusBadge"
        x: tile.imageBounds.x + tile.imageBounds.width - width - 2
        y: tile.imageBounds.y + 2
        visible: tile.showTrashStatus && tile.trashed && tile.thumbnailReady
    }
    DragHandler {
        target: null
        objectName: "externalFileDrag"
        enabled: tile.dragEnabled && tile.thumbnailReady
        acceptedButtons: Qt.LeftButton
        onActiveChanged: {
            if (active) tile.externalDragRequested()
            else tile.externalDragReleased()
        }
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: tile.forceActiveFocus()
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton) tile.contextRequested(mouse.x, mouse.y)
            else tile.selectionRequested(mouse.modifiers)
        }
        onDoubleClicked: mouse => { if (mouse.button === Qt.LeftButton) tile.doubleClicked() }
    }
}
