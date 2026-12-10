pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Asteria

Item {
    id: page
    required property AppearanceSettings appearance
    required property LibraryController library
    property var previewPost: ({})
    property string currentCategory: "colors"
    signal colorRequested(string key, string label, color currentColor)

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.pageMargin
        anchors.topMargin: Theme.pageTopMargin
        spacing: Theme.pageColumnSpacing
        ColumnLayout {
            Layout.preferredWidth: Theme.pageSidebarWidth
            Layout.minimumWidth: Theme.pageSidebarWidth
            Layout.maximumWidth: Theme.pageSidebarWidth
            Layout.fillHeight: true
            UiButton {
                objectName: "colorSettingsIndex"
                text: qsTr("界面颜色")
                primary: page.currentCategory === "colors"
                implicitWidth: implicitContentWidth + 16
                rightPadding: 16
                onClicked: page.currentCategory = "colors"
            }
            UiButton {
                objectName: "namespaceColorSettingsIndex"
                text: qsTr("标签颜色")
                primary: page.currentCategory === "tags"
                implicitWidth: implicitContentWidth + 16
                rightPadding: 16
                onClicked: page.currentCategory = "tags"
            }
            UiButton {
                objectName: "fontSettingsIndex"
                text: qsTr("字体")
                primary: page.currentCategory === "fonts"
                implicitWidth: implicitContentWidth + 16
                rightPadding: 16
                onClicked: page.currentCategory = "fonts"
            }
            UiButton {
                objectName: "gridSettingsIndex"
                text: qsTr("网格")
                primary: page.currentCategory === "grid"
                implicitWidth: implicitContentWidth + 16
                rightPadding: 16
                onClicked: page.currentCategory = "grid"
            }
            Item { Layout.fillHeight: true }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                UiSectionTitle {
                    text: page.currentCategory === "tags" ? qsTr("标签颜色")
                          : page.currentCategory === "fonts" ? qsTr("字体")
                          : page.currentCategory === "grid" ? qsTr("网格") : qsTr("界面颜色")
                }
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "resetAllColors"
                    visible: page.currentCategory === "colors"
                    text: qsTr("恢复默认")
                    onClicked: page.appearance.resetColors()
                }
                UiButton {
                    objectName: "resetNamespaceColors"
                    visible: page.currentCategory === "tags"
                    text: qsTr("恢复默认")
                    onClicked: page.appearance.resetNamespaceColors()
                }
                UiButton {
                    objectName: "resetTypography"
                    visible: page.currentCategory === "fonts"
                    text: qsTr("恢复默认")
                    onClicked: page.appearance.resetTypography()
                }
                UiButton {
                    objectName: "resetGridSettings"
                    visible: page.currentCategory === "grid"
                    text: qsTr("恢复默认")
                    onClicked: page.appearance.resetGridSettings()
                }
            }
            ColorSettings {
                visible: page.currentCategory === "colors"
                Layout.fillWidth: true
                Layout.fillHeight: true
                appearance: page.appearance
                onColorRequested: (key, label, currentColor) => page.colorRequested(key, label, currentColor)
            }
            NamespaceColorSettings {
                visible: page.currentCategory === "tags"
                Layout.fillWidth: true
                Layout.fillHeight: true
                appearance: page.appearance
                library: page.library
                onColorRequested: (key, label, currentColor) => page.colorRequested(key, label, currentColor)
            }
            FontSettings {
                objectName: "fontSettings"
                visible: page.currentCategory === "fonts"
                Layout.fillWidth: true
                Layout.fillHeight: true
                appearance: page.appearance
            }
            GridSettings {
                library: page.library
                objectName: "gridSettings"
                previewPost: page.previewPost
                visible: page.currentCategory === "grid"
                Layout.fillWidth: true
                Layout.fillHeight: true
                appearance: page.appearance
            }
        }
    }
}
