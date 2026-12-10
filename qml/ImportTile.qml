pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria

Item {
    id: tile
    required property ImportWorkspace workspace
    required property int candidateRow
    required property url thumbnailUrl
    required property bool included
    required property string importStatus
    required property bool previewFailed
    required property bool hasError
    property bool inViewport: visible
    signal previewRequested(int row)
    objectName: "import-file-" + candidateRow

    Image {
        id: image
        anchors.fill: parent
        anchors.margins: 6
        source: tile.inViewport ? tile.thumbnailUrl : ""
        asynchronous: true
        autoTransform: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: Math.min(640, Math.ceil(width * Screen.devicePixelRatio))
        sourceSize.height: Math.min(640, Math.ceil(height * Screen.devicePixelRatio))
    }
    Rectangle {
        objectName: "importExcludedOverlay"
        anchors.centerIn: image
        width: image.paintedWidth
        height: image.paintedHeight
        visible: !tile.included && image.status === Image.Ready
        color: Theme.importExcludedOverlay
        opacity: Theme.importExcludedOverlayOpacity
    }
    UiText {
        anchors.centerIn: parent
        visible: !String(tile.thumbnailUrl).length
        text: tile.previewFailed ? qsTr("无法预览") : "…"
        color: tile.previewFailed ? Theme.errorText : Theme.mutedText
    }
    MouseArea {
        anchors.fill: parent
        onClicked: {
            if (tile.previewFailed) tile.workspace.showError(tile.candidateRow)
            else tile.previewRequested(tile.candidateRow)
        }
    }
    DragHandler {
        objectName: "importExternalDrag"
        target: null
        acceptedButtons: Qt.LeftButton
        enabled: tile.inViewport && image.status === Image.Ready
        onActiveChanged: {
            if (active) tile.workspace.startExternalDrag(tile.candidateRow)
            else tile.workspace.endExternalDragGesture()
        }
    }
    CheckBox {
        id: includeBox
        objectName: "import-include-" + tile.candidateRow
        anchors.left: parent.left; anchors.top: parent.top
        width: Theme.controlHeight; height: Theme.controlHeight
        visible: tile.workspace.picking
        enabled: tile.workspace.canChoose
        checked: tile.included
        Accessible.name: qsTr("导入此文件")
        onClicked: tile.workspace.toggle(tile.candidateRow)
        indicator: Rectangle {
            anchors.centerIn: parent
            width: 16; height: 16
            color: Theme.windowBackground
            border.width: 1; border.color: includeBox.visualFocus ? Theme.focus : Theme.mutedText
            UiText { anchors.centerIn: parent; text: includeBox.checked ? "✓" : ""; color: Theme.link }
        }
        contentItem: Item {}
        background: Item {}
    }
    Rectangle {
        anchors.right: parent.right; anchors.bottom: parent.bottom
        width: status.implicitWidth + 8; height: status.implicitHeight + 4
        visible: tile.importStatus.length > 0
        color: Theme.surfaceBackground
        ImportStatusText {
            id: status
            anchors.centerIn: parent
            status: tile.importStatus
        }
        MouseArea { anchors.fill: parent; enabled: tile.hasError; onClicked: tile.workspace.showError(tile.candidateRow) }
    }
    Timer {
        interval: 300; repeat: true
        running: tile.inViewport && !String(tile.thumbnailUrl).length && !tile.previewFailed
        triggeredOnStart: true
        onTriggered: tile.workspace.requestPreview(tile.candidateRow)
    }
}
