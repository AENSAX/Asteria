pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: page
    required property LibraryController library
    property bool shortcutsEnabled: true
    readonly property ImportWorkspace workspace: library.imports
    property real savedScroll: 0
    objectName: "importPage"
    onVisibleChanged: workspace.setPreviewActive(visible && workspace.previewRow >= 0)
    function openPreview(row: int): void { savedScroll = grid.contentY - grid.originY; workspace.openPreview(row) }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pageMargin
        spacing: 8
        Flow {
            Layout.fillWidth: true
            spacing: 8
            UiSectionTitle { text: qsTr("导入任务") }
            UiText {
                objectName: "importBatchId"
                text: page.workspace.batchId || qsTr("待开始")
                color: Theme.mutedText
            }
            UiText {
                visible: page.workspace.scanning
                text: qsTr("扫描中 · %1 个文件").arg(page.workspace.total)
                color: Theme.mutedText
            }
            UiText {
                visible: !page.workspace.scanning && !page.workspace.running && !page.workspace.completed
                text: qsTr("%1 个文件").arg(page.workspace.total)
                color: Theme.mutedText
            }
            UiText {
                visible: page.workspace.running || page.workspace.completed
                text: qsTr("%1 / %2 · 已导入 %3 · 重复 %4 · 失败 %5")
                    .arg(page.workspace.processed).arg(page.workspace.includedCount)
                    .arg(page.workspace.imported).arg(page.workspace.duplicates).arg(page.workspace.failed)
                color: Theme.mutedText
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            visible: page.workspace.total > 0
            UiButton {
                objectName: "importAllButton"
                visible: !page.workspace.picking && !page.workspace.completed && !page.workspace.running
                text: qsTr("全部导入")
                primary: true
                enabled: page.workspace.canStart
                onClicked: page.workspace.start(true)
            }
            UiButton {
                objectName: "importPickButton"
                visible: !page.workspace.picking && !page.workspace.completed && !page.workspace.running
                text: qsTr("开始挑选")
                enabled: page.workspace.canChoose
                onClicked: page.workspace.startPicking()
            }
            UiButton {
                objectName: "importSelectedButton"
                visible: page.workspace.picking && !page.workspace.completed && !page.workspace.running
                text: qsTr("导入这 %1 个文件").arg(page.workspace.includedCount)
                primary: true
                enabled: page.workspace.canStart
                onClicked: page.workspace.start()
            }
            UiButton {
                visible: page.workspace.running
                text: qsTr("取消导入")
                onClicked: page.library.cancelImport()
            }
            UiButton { visible: page.workspace.completed && page.workspace.failed > 0; text: qsTr("重试失败项"); enabled: page.workspace.canAdd; onClicked: page.workspace.retry() }
            UiButton { visible: page.workspace.completed && page.workspace.processed < page.workspace.includedCount; text: qsTr("继续未处理项"); enabled: page.workspace.canAdd; onClicked: page.workspace.retry(true) }
            UiText {
                visible: page.workspace.picking && !page.workspace.running && !page.workspace.completed
                text: qsTr("待导入 %1 · 已排除 %2").arg(page.workspace.includedCount).arg(page.workspace.total-page.workspace.includedCount)
                color: Theme.mutedText
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            visible: page.workspace.picking && page.workspace.previewRow < 0
            UiButton { text: qsTr("全选"); enabled: page.workspace.canChoose; onClicked: page.workspace.setAll(1) }
            UiButton { text: qsTr("全不选"); enabled: page.workspace.canChoose; onClicked: page.workspace.setAll(0) }
            UiButton { text: qsTr("反选"); enabled: page.workspace.canChoose; onClicked: page.workspace.setAll(2) }
            Repeater {
                model: [{value:"all",label:qsTr("全部")},{value:"included",label:qsTr("待导入")},{value:"excluded",label:qsTr("已排除")}]
                UiButton {
                    required property var modelData
                    text: modelData.label
                    primary: page.workspace.filter === modelData.value
                    onClicked: page.workspace.filter = modelData.value
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 2
            visible: page.workspace.running
            color: Theme.progressTrack
            Rectangle { height: parent.height; width: parent.width * page.workspace.processed / Math.max(1,page.workspace.includedCount); color: Theme.accent }
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            GridView {
                id: grid
                readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: grid }
                objectName: "importGrid"
                anchors.fill: parent
                visible: page.workspace.previewRow < 0
                clip: true
                model: page.workspace.files
                cellWidth: Theme.configuredThumbnailSize+12
                cellHeight: cellWidth
                boundsBehavior: Flickable.StopAtBounds
                cacheBuffer: cellHeight
                ScrollBar.vertical: ScrollBar { interactive: true; z: Theme.scrollBarLayer }
                delegate: ImportTile {
                    workspace: page.workspace
                    width: grid.cellWidth; height: grid.cellHeight
                    inViewport: page.visible && page.workspace.total > 0 && grid.visible && y+height>=grid.contentY && y<=grid.contentY+grid.height
                    onPreviewRequested: row => page.openPreview(row)
                }
            }
            UiText {
                anchors.centerIn: parent
                visible: page.workspace.total === 0
                text: page.workspace.scanning ? qsTr("扫描中…") : qsTr("拖入图片或文件夹")
                color: Theme.mutedText
            }
            ColumnLayout {
                anchors.fill: parent
                visible: page.workspace.previewRow >= 0
                spacing: 8
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    UiButton { text: qsTr("网格"); onClicked: page.workspace.closePreview() }
                    UiButton { objectName: "importPrevious"; text: qsTr("上一项"); enabled: page.workspace.previewIndex > 0; onClicked: page.workspace.movePreview(-1) }
                    UiText { objectName: "importPreviewPosition"; text: (page.workspace.previewIndex+1)+" / "+page.workspace.visibleCount; color: Theme.mutedText }
                    UiButton { objectName: "importNext"; text: qsTr("下一项"); enabled: page.workspace.previewIndex+1 < page.workspace.visibleCount; onClicked: page.workspace.movePreview(1) }
                    UiButton {
                        objectName: "importPreviewToggle"
                        visible: !page.workspace.completed
                        text: page.workspace.previewIncluded ? qsTr("待导入") : qsTr("已排除")
                        primary: page.workspace.previewIncluded
                        enabled: page.workspace.canChoose
                        onClicked: page.workspace.toggle(page.workspace.previewRow)
                    }
                    ImportStatusText { status: page.workspace.previewStatus }
                    UiButton {
                        text: qsTr("查看失败原因")
                        visible: page.workspace.previewHasError
                        onClicked: page.workspace.showError(page.workspace.previewRow)
                    }
                }
                Item {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Loader {
                        anchors.fill: parent
                        active: page.visible && page.workspace.previewRow >= 0
                        sourceComponent: Component {
                            PostMediaView {
                                post: page.workspace.preview
                                fitOnly: false
                                dragEnabled: true
                                onExternalDragRequested: file => page.workspace.startExternalDrag(file.postId - 1)
                                onExternalDragReleased: page.workspace.endExternalDragGesture()
                                imageOverlayColor: Theme.importExcludedOverlay
                                imageOverlayOpacity: page.workspace.previewIncluded ? 0 : Theme.importExcludedOverlayOpacity
                                onErrorOccurred: message => page.workspace.errorRequested(message)
                            }
                        }
                    }
                }
            }
        }
    }
    Connections {
        target: page.workspace
        function onCleared() { page.savedScroll = 0; grid.contentY = 0 }
        function onPreviewChanged() {
            if (page.workspace.previewRow < 0) Qt.callLater(function() {
                if (page.workspace.previewRow < 0)
                    grid.contentY = grid.originY + Math.max(0, Math.min(page.savedScroll, grid.contentHeight-grid.height))
            })
        }
    }
    Shortcut { sequence: "Left"; enabled: page.visible && page.shortcutsEnabled && page.workspace.previewRow>=0; onActivated: page.workspace.movePreview(-1) }
    Shortcut { sequence: "Right"; enabled: page.visible && page.shortcutsEnabled && page.workspace.previewRow>=0; onActivated: page.workspace.movePreview(1) }
    Shortcut { sequence: "Space"; autoRepeat: false; enabled: page.visible && page.shortcutsEnabled && page.workspace.previewRow>=0 && page.workspace.canChoose; onActivated: page.workspace.toggle(page.workspace.previewRow) }
    Shortcut { sequence: "Escape"; autoRepeat: false; enabled: page.visible && page.shortcutsEnabled && page.workspace.previewRow>=0; onActivated: page.workspace.closePreview() }
}
