pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import Asteria

ListView {
    id: colorList
    readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: colorList }
    required property AppearanceSettings appearance
    signal colorRequested(string key, string label, color currentColor)
    objectName: "appearanceColorList"
    clip: true
    model: visible ? Theme.colorOptions : []
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    delegate: ColorSettingRow {
        required property var modelData
        width: colorList.width - 12
        appearance: colorList.appearance
        colorKey: modelData.key
        label: modelData.label
        currentColor: Theme[modelData.key]
        onColorRequested: (key, label, currentColor) => colorList.colorRequested(key, label, currentColor)
    }
}
