pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria

Popup {
    id: menu
    required property var options
    required property string currentValue
    signal chosen(string value)
    width: choices.implicitWidth + padding * 2
    padding: 8
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    onEnabledChanged: if (!enabled) close()
    background: Rectangle { color: Theme.surfaceBackground }
    contentItem: Column {
        id: choices
        Repeater {
            model: menu.options
            UiButton {
                required property var modelData
                objectName: modelData.objectName || ""
                text: modelData.label
                primary: menu.currentValue === modelData.value
                horizontalAlignment: Text.AlignLeft
                onClicked: { menu.close(); menu.chosen(modelData.value) }
            }
        }
    }
}
