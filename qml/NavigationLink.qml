import QtQuick
import QtQuick.Controls.Basic
import Asteria

AbstractButton {
    id: link

    property bool selected: false

    implicitWidth: Math.ceil(label.implicitWidth) + 16
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.role: Accessible.PageTab
    Accessible.name: text
    Accessible.selected: selected

    contentItem: UiText {
        id: label
        text: link.text
        color: link.selected || link.down
               ? (link.hovered ? Theme.selectedHoverText : Theme.selectedText)
               : link.hovered ? Theme.linkHover : Theme.link
        font.family: Theme.uiFontFamily
        font.pixelSize: Theme.navigationSize
        font.weight: Font.Bold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        anchors.fill: parent
        anchors.topMargin: 7
        anchors.bottomMargin: 7
        color: "transparent"
        border.width: link.visualFocus ? 1 : 0
        border.color: Theme.focus
    }
}
