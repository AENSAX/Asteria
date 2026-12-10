pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria

TagButton {
    id: link
    required property LibraryController library
    property double tagId: 0
    enabled: library.ready && !library.busy && !library.editing && !library.importing
    onClicked: library.viewTag(tag, tagId)
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: point => { menu.x = point.position.x; menu.y = point.position.y; menu.open() }
    }
    Popup {
        id: menu
        width: Math.max(addAction.implicitWidth, excludeAction.implicitWidth) + leftPadding + rightPadding
        height: actions.implicitHeight + topPadding + bottomPadding
        padding: 8
        margins: 8
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: Theme.surfaceBackground }
        contentItem: Column {
            id: actions
            UiButton {
                id: addAction
                width: parent.width
                text: qsTr("加入当前搜索")
                horizontalAlignment: Text.AlignLeft
                onClicked: { menu.close(); link.library.refineTag(link.tag, false) }
            }
            UiButton {
                id: excludeAction
                width: parent.width
                text: qsTr("从当前搜索排除")
                horizontalAlignment: Text.AlignLeft
                onClicked: { menu.close(); link.library.refineTag(link.tag, true) }
            }
        }
    }
}
