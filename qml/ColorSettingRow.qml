pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Asteria

Rectangle {
    id: row
    required property int index
    required property AppearanceSettings appearance
    required property string colorKey
    required property string label
    required property color currentColor
    property color labelColor: Theme.text
    signal colorRequested(string key, string label, color currentColor)
    objectName: "color-setting-" + colorKey
    height: Theme.controlHeight + 6
    color: index % 2 === 0 ? Theme.surfaceBackground : "transparent"
    RowLayout {
        anchors.fill: parent
        spacing: 12
        UiText {
            Layout.fillWidth: true
            text: row.label
            color: row.labelColor
            elide: Text.ElideRight
        }
        UiButton {
            objectName: "choose-color-" + row.colorKey
            implicitWidth: 28
            implicitHeight: Theme.controlHeight
            contentItem: Item {
                Rectangle {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    color: row.currentColor
                    border.color: Theme.inputBorder
                }
            }
            Accessible.name: row.label
            onClicked: row.colorRequested(row.colorKey, row.label, row.currentColor)
        }
        UiTextField {
            id: hex
            objectName: "color-hex-" + row.colorKey
            Layout.preferredWidth: Math.max(96, Theme.textSize * 6 + 12)
            Layout.preferredHeight: Theme.controlHeight - 2
            text: row.currentColor.toString().toUpperCase()
            validator: RegularExpressionValidator { regularExpression: /^#[0-9a-fA-F]{6}$/ }
            onEditingFinished: {
                if (acceptableInput) row.appearance.setColor(row.colorKey, text)
                text = Qt.binding(function() { return row.currentColor.toString().toUpperCase() })
            }
            Accessible.name: row.label + " HEX"
        }
        UiButton {
            implicitWidth: implicitContentWidth + 8
            text: qsTr("重置")
            enabled: row.appearance.colors[row.colorKey] !== undefined
            onClicked: row.appearance.resetColor(row.colorKey)
        }
    }
}
