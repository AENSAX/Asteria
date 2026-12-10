pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Asteria

FocusScope {
    id: page

    required property LibraryController library
    property bool backNavigationEnabled: true
    property alias searchText: searchField.text
    signal mediaError(string message)
    property var editViewport: null
    property bool restoreEditViewportPending: false
    function restoreEditViewport(): void {
        if (!restoreEditViewportPending || !editViewport || !visible || library.fileEditing
            || library.busy || library.loadingPost || library.collectionLoading) return
        Qt.callLater(function() {
            if (!page.restoreEditViewportPending || !page.visible || page.library.fileEditing
                || page.library.busy || page.library.loadingPost || page.library.collectionLoading) return
            if (page.editViewport.detail && page.library.selectedPostId > 0) {
                const viewer = mediaLoader.item as PostMediaView
                if (!viewer) return
                detailQueue.restoreViewport(page.editViewport.queueX)
                viewer.restoreViewport(page.editViewport.media)
            } else if (!page.editViewport.detail) {
                postsGrid.contentY = Math.max(0, Math.min(page.editViewport.gridY, postsGrid.contentHeight - postsGrid.height))
            }
            page.restoreEditViewportPending = false
        })
    }
    onVisibleChanged: if (visible) restoreEditViewport()
    Connections {
        target: page.library
        function onFileEditStarting() {
            const viewer = mediaLoader.item as PostMediaView
            page.restoreEditViewportPending = false
            page.editViewport = {detail: page.library.detailView, gridY: postsGrid.contentY,
                queueX: detailQueue.captureViewport(), media: viewer ? viewer.captureViewport() : null}
        }
        function onFileEditReturned() { page.restoreEditViewportPending = true; page.restoreEditViewport() }
        function onViewportRestoreCancelled() { page.restoreEditViewportPending = false }
        function onPostCountChanged() { page.restoreEditViewport() }
        function onSelectedPostChanged() { page.restoreEditViewport() }
        function onGridPageChanged() { page.restoreEditViewport() }
        function onStateChanged() { page.restoreEditViewport() }
    }

    readonly property bool keyboardNavigationEnabled: visible && backNavigationEnabled && library.ready
        && !library.busy && !library.importing && !detailMenu.visible
        && !detailQueue.orderDragActive && !postsGrid.navigationBlocked
        && !library.editing && !searchField.activeFocus && !postSidebar.informationFocused

    Shortcut {
        sequence: "Escape"
        context: Qt.WindowShortcut
        enabled: page.visible && page.backNavigationEnabled && page.library.detailView
                 && !page.library.editing && !page.library.busy && !page.library.importing
                 && !searchField.activeFocus && !detailMenu.visible && !detailQueue.orderDragActive
        onActivated: page.library.showGrid()
    }

    Shortcut {
        sequence: "Left"
        context: Qt.WindowShortcut
        enabled: page.keyboardNavigationEnabled
        onActivated: {
            if (page.library.detailView) page.library.moveSelection(-1)
            else page.library.setGridPage(page.library.gridPage - 1)
        }
    }
    Shortcut {
        sequence: "Right"
        context: Qt.WindowShortcut
        enabled: page.keyboardNavigationEnabled
        onActivated: {
            if (page.library.detailView) page.library.moveSelection(1)
            else page.library.setGridPage(page.library.gridPage + 1)
        }
    }

    Shortcut {
        sequence: "Ctrl+A"
        context: Qt.WindowShortcut
        enabled: page.visible && !page.library.detailView && !page.library.editing && !page.library.busy && !searchField.activeFocus && !postSidebar.informationFocused
        onActivated: page.library.selectGridPage()
    }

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
            spacing: 20

            TagSearchField {
                id: searchField
                objectName: "postSearch"
                library: page.library
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                enabled: !page.library.busy && !page.library.editing
            }

            PostSidebar {
                id: postSidebar
                objectName: "postSidebar"
                Layout.fillWidth: true
                Layout.fillHeight: true
                library: page.library
                post: ({})
                Binding on post {
                    when: !page.library.loadingPost
                    value: page.library.selectedPost
                    restoreMode: Binding.RestoreNone
                }
                editEnabled: !page.library.busy && !page.library.importing && !page.library.loadingPost
                             && (!page.library.detailView || (mediaLoader.item as PostMediaView)?.currentFile === true)
                editing: page.library.editing
                onEditRequested: page.library.beginEdit()
                onRestoreRequested: page.library.restorePost(page.library.selectedPostId)
            }
        }

        ColumnLayout {
            visible: !page.library.detailView
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            Flow {
                objectName: "postsHeading"
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                spacing: 10
                UiSectionTitle { text: qsTr("帖子") }
                UiText { text: page.library.postCount; color: Theme.mutedText }
                UiText {
                    objectName: "gridSelectionSummary"
                    visible: page.library.gridSelectedCount > 0
                    text: qsTr("已选 %1（本页）").arg(page.library.gridSelectedCount)
                    color: Theme.mutedText
                }
                UiText { visible: text.length > 0; text: page.library.collectionLabel; color: Theme.mutedText }
            }

            PostGrid {
                id: postsGrid
                library: page.library
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
            RowLayout {
                objectName: "gridPagination"
                visible: page.library.postCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "previousGridPage"
                    text: qsTr("上一页")
                    enabled: page.library.ready && !page.library.editing && page.library.gridPage > 1
                    onClicked: page.library.setGridPage(page.library.gridPage - 1)
                }
                UiText {
                    objectName: "gridPageIndicator"
                    text: page.library.gridPage + " / " + page.library.gridPageCount
                    color: Theme.mutedText
                }
                UiButton {
                    objectName: "nextGridPage"
                    text: qsTr("下一页")
                    enabled: page.library.ready && !page.library.editing && page.library.gridPage < page.library.gridPageCount
                    onClicked: page.library.setGridPage(page.library.gridPage + 1)
                }
                Item { Layout.fillWidth: true }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: page.library.detailView
            spacing: 12

            PostQueue {
                id: detailQueue
                Layout.fillWidth: true
                Layout.preferredHeight: 72
                library: page.library
            }

            UiText {
                objectName: "batchPreviewCaption"
                Layout.fillWidth: true
                visible: page.library.batchEditing
                text: qsTr("文件预览 · %1").arg(page.library.selectedPost.fileName || "")
                color: Theme.mutedText
                elide: Text.ElideRight
            }
            Item {
                id: detailContent
                objectName: "detailContent"
                Layout.fillWidth: true
                Layout.fillHeight: true

                Loader {
                    id: mediaLoader
                    objectName: "mediaViewerLoader"
                    onLoaded: page.restoreEditViewport()
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: page.library.fileEditing ? postEditor.top : parent.bottom
                    anchors.bottomMargin: page.library.fileEditing ? 12 : 0
                    active: page.visible && page.library.detailView
                            && page.library.selectedPostId > 0 && (page.library.loadingPost || !!page.library.selectedPost.mediaUrl)
                    sourceComponent: Component {
                        PostMediaView {
                            post: page.library.loadingPost ? null : page.library.selectedPost
                            fitOnly: page.library.fileEditing
                            dragEnabled: page.library.ready && !page.library.ordering
                            onExternalDragRequested: file => page.library.startExternalDrag(file.postId, false)
                            onExternalDragReleased: page.library.endExternalDragGesture()
                            onErrorOccurred: message => page.mediaError(message)
                        }
                    }
                }
                MouseArea {
                    anchors.fill: mediaLoader
                    acceptedButtons: Qt.RightButton
                    enabled: (mediaLoader.item as PostMediaView)?.currentFile === true
                             && !page.library.editing && !page.library.busy
                    onClicked: mouse => {
                        page.library.selectPost(page.library.selectedPostId)
                        detailMenu.x = Math.max(0, Math.min(mouse.x, width - detailMenu.width))
                        detailMenu.y = Math.max(0, Math.min(mouse.y, height - detailMenu.height))
                        detailMenu.open()
                    }
                    PostContextMenu { id: detailMenu; library: page.library }
                }
                PostEditor {
                    id: postEditor
                    objectName: "postEditor"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: page.library.fileEditing
                        ? Math.min(Math.max(0, detailContent.height - 76),
                                   Math.max(Math.floor(detailContent.height / 3), Theme.controlHeight * 5 + 32)) : 0
                    visible: page.library.fileEditing
                    library: page.library
                }
            }
        }
    }
}
