pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Asteria

Item {
    id: page
    required property LibraryController library
    signal directoryRequested(bool originals)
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
            UiButton { text: qsTr("文件位置"); primary: true }
            Item { Layout.fillHeight: true }
        }
        UiScrollView {
            id: viewport
            Layout.fillWidth: true
            implicitWidth: 0
            Layout.preferredWidth: 0
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            Column {
                width: viewport.availableWidth
                spacing: 20
                UiSectionTitle { text: qsTr("文件位置") }
                Repeater {
                    model: [{label:qsTr("原图"),originals:true},{label:qsTr("缩略图"),originals:false}]
                    delegate: Column {
                        id: directoryRow
                        required property var modelData
                        width: viewport.availableWidth
                        spacing: 6
                        UiText { text: directoryRow.modelData.label }
                        Item {
                            width: parent.width
                            height: Math.max(pathText.implicitHeight, changeButton.height)
                            UiText {
                                id: pathText
                                objectName: directoryRow.modelData.originals ? "mediaDirectoryPath" : "thumbnailDirectoryPath"
                                width: Math.max(0, parent.width - changeButton.width - 12)
                                text: directoryRow.modelData.originals ? page.library.mediaDirectory : page.library.thumbnailDirectory
                                color: Theme.mutedText
                                wrapMode: Text.WrapAnywhere
                            }
                            UiButton {
                                id: changeButton
                                anchors.right: parent.right
                                text: qsTr("更改")
                                opensExternal: true
                                enabled: page.library.ready && !page.library.busy && !page.library.importing && !page.library.editing
                                onClicked: page.directoryRequested(directoryRow.modelData.originals)
                            }
                        }
                    }
                }
            }
        }
    }
}
