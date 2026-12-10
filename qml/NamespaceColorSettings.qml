pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

ColumnLayout {
    id: panel
    required property AppearanceSettings appearance
    required property LibraryController library
    signal colorRequested(string key, string label, color currentColor)
    spacing: 12
    readonly property var names: {
        const names = [""].concat(Object.keys(Theme.defaultNamespaceColors))
        const groups = [library.namespaceNames, appearance.namespaceNames]
        for (const group of groups)
            for (const name of group)
                if (names.indexOf(name) < 0) names.push(name)
        return names
    }
    function addNamespace(): void {
        const name = namespaceInput.text.trim()
        if (name.length > 0 && appearance.setColor("namespace:" + name, String(Theme.namespaceColor(name))))
            namespaceInput.text = ""
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        UiTextField {
            id: namespaceInput
            objectName: "namespaceColorName"
            Layout.fillWidth: true
            maximumLength: 4096
            placeholderText: "namespace"
            Accessible.name: qsTr("namespace 名称")
            onAccepted: panel.addNamespace()
        }
        UiButton {
            objectName: "addNamespaceColor"
            text: qsTr("添加")
            enabled: namespaceInput.text.trim().length > 0
            onClicked: panel.addNamespace()
        }
    }
    ListView {
        id: rows
        readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: rows }
        objectName: "namespaceColorList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.visible ? panel.names : []
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        delegate: ColorSettingRow {
            required property string modelData
            width: rows.width - 12
            appearance: panel.appearance
            colorKey: "namespace:" + modelData
            label: modelData.length > 0 ? modelData + ":" : qsTr("描述标签")
            currentColor: Theme.namespaceColor(modelData)
            labelColor: currentColor
            onColorRequested: (key, label, currentColor) => panel.colorRequested(key, label, currentColor)
        }
    }
}
