pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs as NativeDialogs
import Asteria

Item {
    id: page
    required property LibraryController library
    readonly property TaggerController ai: library.ai
    readonly property bool canConfigure: ai.ready && !library.busy && !library.editing && !library.importing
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
            UiButton { text: qsTr("标签生成"); primary: true; horizontalAlignment: Text.AlignLeft }
            Item { Layout.fillHeight: true }
        }
        UiScrollView {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumWidth: 0; Layout.minimumHeight: 0
            implicitWidth: 0; implicitHeight: 0
            contentWidth: availableWidth
            contentHeight: form.implicitHeight
            ColumnLayout {
                id: form
                width: scroll.availableWidth
                spacing: Theme.pageMargin
                UiSectionTitle { text: qsTr("标签生成") }
                UiCheckBox {
                    objectName: "aiEnabled"
                    text: qsTr("使用人工智能生成标签")
                    checked: page.ai.enabled
                    enabled: page.canConfigure
                    onClicked: page.ai.enabled = checked
                }
                UiCheckBox {
                    objectName: "aiChineseTags"
                    text: qsTr("中文标签")
                    checked: page.ai.chineseTags
                    enabled: page.canConfigure
                    onClicked: page.ai.chineseTags = checked
                }
                UiSectionTitle { text: qsTr("模型") }
                UiButton {
                    id: modelChoice
                    objectName: "aiModelChoice"
                    horizontalAlignment: Text.AlignLeft
                    enabled: page.canConfigure
                    text: {
                        for (let i=0;i<page.ai.models.length;++i)
                            if (page.ai.models[i].value === page.ai.model) return page.ai.models[i].label
                        return ""
                    }
                    onClicked: modelMenu.open()
                    UiChoiceMenu {
                        id: modelMenu
                        y: modelChoice.height
                        options: page.ai.models
                        currentValue: page.ai.model
                        onChosen: value => page.ai.model = value
                    }
                }
                UiSectionTitle { text: qsTr("模型下载位置") }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.pageMargin
                    UiTextField {
                        objectName: "aiModelDirectory"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.maximumWidth: Theme.artistContentWidth
                        text: page.ai.directory
                        readOnly: true
                    }
                    UiButton {
                        text: qsTr("更改")
                        opensExternal: true
                        enabled: page.canConfigure
                        onClicked: directoryDialog.open()
                    }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    UiButton {
                        objectName: "aiDownloadModel"
                        text: qsTr("下载模型")
                        enabled: page.canConfigure && page.ai.enabled
                        onClicked: page.ai.downloadModel()
                    }
                    UiButton {
                        objectName: "aiCancelTask"
                        text: qsTr("取消")
                        visible: page.ai.busy
                        onClicked: page.ai.cancel()
                    }
                }
                UiText {
                    objectName: "aiStatus"
                    Layout.fillWidth: true
                    text: page.ai.status
                    color: Theme.mutedText
                    wrapMode: Text.Wrap
                }
            }
        }
    }
    NativeDialogs.FolderDialog {
        id: directoryDialog
        title: qsTr("选择模型下载目录")
        onAccepted: page.ai.setDirectory(selectedFolder)
    }
}
