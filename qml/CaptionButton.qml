import QtQuick
import QtQuick.Controls.Basic
import Asteria

AbstractButton {
    id: button

    required property string operation
    property bool restored: false
    readonly property color ink: !enabled ? Theme.mutedText
                                 : operation === "close" && (hovered || down) ? Theme.errorText
                                 : down ? Theme.selectedHoverText
                                 : hovered ? Theme.selectedText : Theme.captionInk

    implicitWidth: Theme.captionButtonWidth
    implicitHeight: Theme.titleBarHeight
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    font.family: Theme.uiFontFamily
    Accessible.name: text
    ToolTip.text: text
    ToolTip.visible: hovered
    ToolTip.delay: 700

    background: Rectangle {
        color: "transparent"
        border.width: button.visualFocus ? 1 : 0
        border.color: Theme.focus
    }

    contentItem: Item {
        Item {
            anchors.centerIn: parent
            width: 10
            height: 10

            Rectangle {
                visible: button.operation === "minimize"
                anchors.centerIn: parent
                width: 8
                height: 1
                color: button.ink
            }

            Rectangle {
                visible: button.operation === "maximize" && button.restored
                x: 3
                y: 0
                width: 6
                height: 1
                color: button.ink
            }

            Rectangle {
                visible: button.operation === "maximize" && button.restored
                x: 8
                y: 0
                width: 1
                height: 6
                color: button.ink
            }

            Rectangle {
                visible: button.operation === "maximize"
                x: 1
                y: button.restored ? 2 : 1
                width: button.restored ? 6 : 8
                height: button.restored ? 6 : 8
                color: "transparent"
                border.color: button.ink
            }

            Rectangle {
                visible: button.operation === "close"
                anchors.centerIn: parent
                width: 11
                height: 1
                rotation: 45
                color: button.ink
                antialiasing: true
            }

            Rectangle {
                visible: button.operation === "close"
                anchors.centerIn: parent
                width: 11
                height: 1
                rotation: -45
                color: button.ink
                antialiasing: true
            }
        }
    }
}
