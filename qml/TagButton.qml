pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiButton {
    id: button
    required property string tag
    text: tag
    compact: true
    wrapText: true
    horizontalAlignment: Text.AlignLeft
    textColor: Theme.tagColor(button.tag)
    hoverTextColor: Qt.tint(button.textColor, Qt.rgba(1, 1, 1, 0.2))
    selectedTextColor: Qt.tint(button.textColor, Qt.rgba(1, 1, 1, 0.4))
    selectedHoverTextColor: Qt.tint(button.textColor, Qt.rgba(1, 1, 1, 0.6))
}
