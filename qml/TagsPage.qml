pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: page
    objectName: "tagsPage"
    required property LibraryController library
    readonly property TagController tags: library.tags
    readonly property bool browsing: library.ready && !library.editing && !library.busy && !library.importing
    onVisibleChanged: tags.setActive(visible)
    Component.onCompleted: tags.setActive(visible)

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
            spacing: Theme.artistSectionSpacing
            UiTextField {
                id: searchField
                objectName: "tagDirectorySearch"
                Layout.fillWidth: true
                placeholderText: qsTr("查找标签")
                maximumLength: 4096
                enabled: page.browsing
                text: page.tags.searchText
                onTextEdited: page.tags.search(text)
            }
            UiScrollView {
                id: sidebar
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                contentItem: Flickable {
                    contentWidth: width
                    contentHeight: sidebarContent.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    Column {
                        id: sidebarContent
                        width: sidebar.availableWidth
                        spacing: Theme.artistSectionSpacing
                        Column {
                            width: parent.width
                            spacing: Theme.sidebarRowSpacing
                            Repeater {
                                model: page.tags.namespaces
                                delegate: UiButton {
                                    id: category
                                    required property var modelData
                                    width: parent.width
                                    compact: true
                                    text: modelData.id === -1 ? qsTr("全部") : modelData.id === 0 ? qsTr("描述") : modelData.name
                                    enabled: page.browsing
                                    primary: page.tags.namespaceId === modelData.id
                                    horizontalAlignment: Text.AlignLeft
                                    onClicked: page.tags.namespaceId = modelData.id
                                    contentItem: Row {
                                        spacing: Theme.artistFieldSpacing
                                        UiText { width: Math.max(0, category.width - categoryCount.implicitWidth - parent.spacing); text: category.text; font: category.font; color: category.primary ? Theme.selectedText : category.hovered ? Theme.linkHover : Theme.link; elide: Text.ElideRight }
                                        UiText { id: categoryCount; text: category.modelData.count; color: Theme.mutedText }
                                    }
                                }
                            }
                        }
                        Column {
                            width: parent.width
                            spacing: Theme.sidebarHeadingSpacing
                            visible: page.tags.selectedId > 0
                            UiSectionTitle { text: qsTr("当前标签") }
                            UiText { objectName: "selectedTagName"; width: parent.width; text: page.tags.selected.fullName || ""; color: Theme.tagColor(text); wrapMode: Text.WrapAnywhere }
                            UiText { text: qsTr("文件 %1").arg(page.tags.selected.fileCount || 0); color: Theme.mutedText }
                            UiText { text: qsTr("回收站 %1").arg(page.tags.selected.trashCount || 0); color: Theme.mutedText }
                            UiButton { objectName: "deleteTag"; compact: true; text: qsTr("删除标签"); horizontalAlignment: Text.AlignLeft; enabled: page.tags.canModify; onClicked: page.tags.requestDeletion() }
                            UiButton { objectName: "renameTag"; compact: true; text: qsTr("重命名"); horizontalAlignment: Text.AlignLeft; enabled: page.tags.canModify; onClicked: page.tags.beginRename() }
                        }
                    }
                }
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ColumnLayout {
                anchors.fill: parent
                spacing: Theme.artistFieldSpacing
                visible: !page.tags.editing
                Row {
                    Layout.fillWidth: true
                    spacing: Theme.artistStyleSpacing
                    UiSectionTitle { text: qsTr("标签") }
                    UiText { objectName: "tagDirectoryTotal"; text: page.tags.total; color: Theme.mutedText }
                }
                Row {
                    Layout.fillWidth: true
                    spacing: Theme.artistFieldSpacing
                    UiSectionTitle { width: Math.max(0, parent.width - Theme.tagCountColumnWidth * 2 - parent.spacing * 2); text: qsTr("名称") }
                    UiSectionTitle { width: Theme.tagCountColumnWidth; text: qsTr("文件"); horizontalAlignment: Text.AlignRight }
                    UiSectionTitle { width: Theme.tagCountColumnWidth; text: qsTr("回收站"); horizontalAlignment: Text.AlignRight }
                }
                ListView {
                    id: list
                    readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: list }
                    objectName: "tagDirectoryList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: page.tags.model
                    clip: true
                    enabled: page.browsing && !page.tags.loading
                    keyNavigationEnabled: false
                    boundsBehavior: Flickable.StopAtBounds
                    Keys.onUpPressed: page.tags.move(-1)
                    Keys.onDownPressed: page.tags.move(1)
                    delegate: Item {
                        id: row
                        required property var tagId
                        required property string tagName
                        required property int fileCount
                        required property int trashCount
                        required property int index
                        objectName: "tag-row-" + tagId
                        width: list.width
                        height: Math.max(tagLabel.implicitHeight, Theme.compactControlHeight) + Theme.sidebarRowSpacing * 2
                        Rectangle { anchors.fill: parent; color: row.index % 2 ? Theme.surfaceBackground : "transparent" }
                        MouseArea { anchors.fill: parent; onClicked: { list.forceActiveFocus(); page.tags.selectRow(row.index) } }
                        Row {
                            anchors.fill: parent
                            anchors.topMargin: Theme.sidebarRowSpacing
                            spacing: Theme.artistFieldSpacing
                            TagButton {
                                id: tagLabel
                                width: Math.max(0, row.width - Theme.tagCountColumnWidth * 2 - parent.spacing * 2)
                                tag: row.tagName
                                primary: page.tags.selectedId === row.tagId
                                focusPolicy: Qt.NoFocus
                                onClicked: { list.forceActiveFocus(); page.tags.selectRow(row.index) }
                            }
                            UiButton {
                                objectName: "tag-files-" + row.tagId
                                width: Theme.tagCountColumnWidth
                                compact: true
                                horizontalAlignment: Text.AlignRight
                                text: row.fileCount
                                enabled: row.fileCount > 0
                                focusPolicy: Qt.NoFocus
                                onClicked: page.tags.viewFiles(row.index)
                            }
                            UiText { width: Theme.tagCountColumnWidth; text: row.trashCount; color: Theme.mutedText; horizontalAlignment: Text.AlignRight; height: Theme.compactControlHeight; verticalAlignment: Text.AlignVCenter }
                        }
                    }
                    ScrollBar.vertical: ScrollBar { }
                    Connections {
                        target: page.tags
                        function onSelectionChanged() {
                            Qt.callLater(function() {
                                if (page.tags.selectedRow >= 0 && page.tags.selectedRow < list.count)
                                    list.positionViewAtIndex(page.tags.selectedRow, ListView.Contain)
                            })
                        }
                    }
                    BusyIndicator { anchors.centerIn: parent; running: page.tags.loading; visible: running }
                    UiText { anchors.centerIn: parent; visible: !page.tags.loading && !page.tags.failed && page.tags.total === 0; text: qsTr("没有匹配的标签"); color: Theme.mutedText }
                    UiButton { anchors.centerIn: parent; visible: page.tags.failed; text: qsTr("重试"); onClicked: page.tags.retry() }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: page.tags.total > 0
                    Item { Layout.fillWidth: true }
                    UiButton { objectName: "previousTagPage"; text: qsTr("上一页"); enabled: page.browsing && !page.tags.loading && page.tags.page > 1; onClicked: page.tags.setPage(page.tags.page - 1) }
                    UiText { text: page.tags.page + " / " + page.tags.pageCount; color: Theme.mutedText }
                    UiButton { objectName: "nextTagPage"; text: qsTr("下一页"); enabled: page.browsing && !page.tags.loading && page.tags.page < page.tags.pageCount; onClicked: page.tags.setPage(page.tags.page + 1) }
                    Item { Layout.fillWidth: true }
                }
            }
            TagRenameEditor { anchors.fill: parent; tags: page.tags; visible: page.tags.editing }
        }
    }
}
