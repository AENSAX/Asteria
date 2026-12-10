pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import Asteria

AbstractButton {
    id: button
    property color textColor: Theme.link
    property color hoverTextColor: Theme.linkHover
    property color selectedTextColor: Theme.selectedText
    property color selectedHoverTextColor: Theme.selectedHoverText
    property bool compact: false
    property bool wrapText: false
    property bool primary: false
    property bool opensExternal: false
    property int horizontalAlignment: Text.AlignHCenter

    implicitWidth: Math.max(68, buttonContent.implicitWidth + 24)
    implicitHeight: Math.max(button.compact ? Theme.compactControlHeight : Theme.controlHeight, buttonContent.implicitHeight)
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    font.family: Theme.uiFontFamily
    font.pixelSize: Theme.textSize
    font.weight: primary ? Font.Bold : Font.Normal
    font.hintingPreference: Font.PreferFullHinting
    Accessible.name: text
    Accessible.description: opensExternal ? qsTr("打开系统窗口或外部应用") : ""
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    contentItem: Item {
        id: buttonContent
        implicitWidth: label.implicitWidth
        implicitHeight: label.implicitHeight

        UiText {
            id: label
            x: button.horizontalAlignment === Text.AlignLeft ? 0
               : button.horizontalAlignment === Text.AlignRight ? buttonContent.width - implicitWidth
               : (buttonContent.width - implicitWidth) / 2
            anchors.verticalCenter: parent.verticalCenter
            width: button.wrapText ? buttonContent.width : implicitWidth
            wrapMode: button.wrapText ? Text.WrapAnywhere : Text.NoWrap
            text: button.text
            color: !button.enabled ? Theme.mutedText
                   : button.down ? button.selectedHoverTextColor
                   : button.hovered ? (button.primary ? button.selectedHoverTextColor : button.hoverTextColor)
                   : button.primary ? button.selectedTextColor : button.textColor
            font: button.font
        }
    }
    background: Rectangle {
        color: "transparent"
        border.width: button.visualFocus ? 1 : 0
        border.color: Theme.focus
    }
}
