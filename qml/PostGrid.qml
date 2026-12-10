pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria

GridView {
    id: grid
    readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: grid }
    required property LibraryController library
    objectName: "fileDisplayArea"
    clip: true
    model: library.gridPosts
    property int displayedPage: library.gridPage
    property int displayedPageSize: library.gridPageSize
    readonly property int firstRow: (library.gridPage - 1) * library.gridPageSize
    readonly property bool navigationBlocked: contextMenu.visible || orderDrag.active || blank.pressed
    onDisplayedPageChanged: { contentY = 0; blank.cancelBox(); contextMenu.close() }
    onDisplayedPageSizeChanged: { contentY = 0; blank.cancelBox(); contextMenu.close() }
    onVisibleChanged: if (!visible) { blank.cancelBox(); contextMenu.close() }
    cellWidth: Theme.configuredThumbnailSize + 12
    cellHeight: Theme.configuredThumbnailSize + 12
    boundsBehavior: Flickable.StopAtBounds
    cacheBuffer: cellHeight
    ScrollBar.vertical: ScrollBar {
        objectName: "gridScrollBar"
        policy: ScrollBar.AsNeeded
        interactive: true
        z: Theme.scrollBarLayer
    }
    function openContext(row: int, px: real, py: real): void {
        if (library.busy || library.editing || library.importing) return
        library.prepareGridContext(row)
        if (library.gridSelectedCount === 0) return
        contextMenu.x = Math.max(0, Math.min(px, width - contextMenu.width))
        contextMenu.y = Math.max(0, Math.min(py, height - contextMenu.height))
        contextMenu.open()
    }
    delegate: PostThumbnail {
        id: tile
        required property int index
        objectName: "grid-post-" + postId
        width: grid.cellWidth
        height: grid.cellHeight
        showTrashStatus: true
        dragEnabled: grid.library.ready && !grid.library.ordering
        onExternalDragRequested: grid.library.startExternalDrag(postId)
        onExternalDragReleased: grid.library.endExternalDragGesture()
        selected: grid.library.gridSelectedCount > 0 && grid.library.isGridSelected(grid.firstRow + index)
        onThumbnailNeeded: grid.library.ensureThumbnail(postId)
        onClicked: grid.library.selectGridRow(grid.firstRow + index, Qt.NoModifier)
        onSelectionRequested: modifiers => grid.library.selectGridRow(grid.firstRow + index, modifiers)
        onDoubleClicked: grid.library.openPost(postId)
        onContextRequested: (px, py) => {
            const point = tile.mapToItem(grid, px, py)
            grid.openContext(grid.firstRow + index, point.x, point.y)
        }
    }
    // Handles the blank area only; file presses continue to the thumbnail.
    MouseArea {
        id: blank
        objectName: "gridBlankSelectionArea"
        parent: grid
        anchors.fill: parent
        z: 10
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        preventStealing: true
        enabled: !grid.library.busy && !grid.library.editing && !grid.library.ordering
        property point origin: Qt.point(0,0)
        property point current: Qt.point(0,0)
        property bool draggingBox: false
        property bool additive: false
        function cancelBox(): void { draggingBox = false }
        function updateBox(): void {
            const left = Math.min(origin.x, current.x), right = Math.max(origin.x, current.x)
            const top = Math.min(origin.y, current.y), bottom = Math.max(origin.y, current.y)
            const columns = Math.max(1, Math.floor(grid.width / grid.cellWidth))
            let rows = []
            for (let i = 0; i < grid.count; ++i) {
                const x = i % columns * grid.cellWidth + 6, y = Math.floor(i / columns) * grid.cellHeight + 6
                if (left <= x + grid.cellWidth - 12 && right >= x && top <= y + grid.cellHeight - 12 && bottom >= y)
                    rows.push(grid.firstRow + i)
            }
            grid.library.updateGridBox(rows)
        }
        onPressed: mouse => {
            const index = grid.indexAt(mouse.x + grid.contentX, mouse.y + grid.contentY)
            if (mouse.button === Qt.RightButton) { mouse.accepted = false; return }
            const item = grid.itemAtIndex(index) as PostThumbnail
            if (item) {
                const point = grid.mapToItem(item, mouse.x, mouse.y)
                const rect = item.imageBounds
                if (point.x >= rect.x && point.x <= rect.x + rect.width && point.y >= rect.y && point.y <= rect.y + rect.height) {
                    mouse.accepted = false; return
                }
            }
            grid.forceActiveFocus()
            origin = Qt.point(mouse.x + grid.contentX, mouse.y + grid.contentY)
            current = origin
            additive = !!(mouse.modifiers & Qt.ControlModifier)
            draggingBox = false
        }
        onPositionChanged: mouse => {
            if (!pressed || pressedButtons !== Qt.LeftButton) return
            current = Qt.point(mouse.x + grid.contentX, mouse.y + grid.contentY)
            if (!draggingBox && Math.max(Math.abs(current.x-origin.x), Math.abs(current.y-origin.y)) >= 4) {
                grid.library.beginGridBox(additive); draggingBox = true
            }
            if (draggingBox) updateBox()
        }
        onReleased: mouse => {
            if (mouse.button === Qt.LeftButton && !draggingBox && !additive) grid.library.clearGridSelection()
            draggingBox = false
        }
        onCanceled: cancelBox()
        Rectangle {
            objectName: "gridSelectionBox"
            visible: blank.draggingBox
            x: Math.min(blank.origin.x, blank.current.x) - grid.contentX
            y: Math.min(blank.origin.y, blank.current.y) - grid.contentY
            width: Math.abs(blank.current.x-blank.origin.x)
            height: Math.abs(blank.current.y-blank.origin.y)
            color: "transparent"
            border.width: 1
            border.color: Theme.thumbnailSelection
        }
    }
    MouseArea {
        parent: grid
        anchors.fill: parent
        z: 11
        acceptedButtons: Qt.RightButton
        onClicked: mouse => {
            const index = grid.indexAt(mouse.x + grid.contentX, mouse.y + grid.contentY)
            grid.openContext(index < 0 ? -1 : grid.firstRow + index, mouse.x, mouse.y)
        }
    }
    PostOrderDrag { id: orderDrag; library: grid.library; view: grid }
    PostContextMenu { id: contextMenu; parent: grid; library: grid.library }
}
