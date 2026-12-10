pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

CheckBox {
    id: control
    implicitHeight: Theme.controlHeight
    indicator: Rectangle {
        x: 0
        y: (control.height - height) / 2
        width: Theme.checkBoxSize
        height: Theme.checkBoxSize
        color: "transparent"
        border.width: 1
        border.color: control.visualFocus ? Theme.focus : Theme.mutedText
        UiText {
            anchors.centerIn: parent
            text: control.checked ? "✓" : ""
            color: Theme.link
            font.pixelSize: Theme.checkBoxSize
        }
    }
    contentItem: UiText {
        leftPadding: Theme.checkBoxSize + Theme.checkBoxGap
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        text: control.text
        color: !control.enabled ? Theme.mutedText : control.checked ? Theme.selectedText : Theme.text
    }
    background: Item {}
}
