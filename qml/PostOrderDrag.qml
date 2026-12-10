pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import Asteria

Item {
    id: order
    required property LibraryController library
    // Both callers are virtual Flickable views with indexAt/itemAtIndex.
    required property var view
    property bool horizontal: false
    property bool active: false
    property double sourceId: 0
    property double targetId: 0
    property bool after: false
    property point cursor: Qt.point(0, 0)
    property url thumbnail: ""
    property rect insertion: Qt.rect(0, 0, 0, 0)
    property bool restorePending: false
    property point savedScroll: Qt.point(0, 0)
    parent: view
    anchors.fill: parent
    z: 30
    objectName: horizontal ? "queueOrderDrag" : "gridOrderDrag"

    function cancel(): void { active = false; sourceId = 0; targetId = 0; thumbnail = "" }
    function start(point: point): void {
        if (!library.ordering || library.busy || library.editing || library.importing) return
        const index = view.indexAt(point.x + view.contentX, point.y + view.contentY)
        const tile = view.itemAtIndex(index) as PostThumbnail
        if (!tile || !tile.thumbnailReady || tile.postId <= 0) return
        sourceId = tile.postId
        thumbnail = tile.thumbnailUrl
        cursor = point
        library.selectPost(sourceId)
        active = true
        updateTarget()
    }
    function updateTarget(): void {
        targetId = 0
        if (!active || cursor.x < 0 || cursor.y < 0 || cursor.x >= width || cursor.y >= height) return
        let index = view.indexAt(cursor.x + view.contentX, cursor.y + view.contentY)
        let tile = view.itemAtIndex(index) as PostThumbnail
        if (!tile && view.count > 0) {
            const last = view.itemAtIndex(view.count - 1) as PostThumbnail
            if (last && (horizontal ? cursor.x + view.contentX >= last.x + last.width : cursor.y + view.contentY >= last.y)) tile = last
        }
        if (!tile || tile.postId <= 0) return
        const point = tile.mapToItem(order, 0, 0)
        const columns = horizontal ? 1 : Math.max(1, Math.floor(view.width / view.cellWidth))
        const side = horizontal || columns > 1
        after = side ? cursor.x >= point.x + tile.width / 2 : cursor.y >= point.y + tile.height / 2
        targetId = tile.postId
        insertion = side ? Qt.rect(point.x + (after ? tile.width : 0) - Theme.orderMarkerWidth / 2, point.y, Theme.orderMarkerWidth, tile.height)
                         : Qt.rect(point.x, point.y + (after ? tile.height : 0) - Theme.orderMarkerWidth / 2, tile.width, Theme.orderMarkerWidth)
    }
    function finish(): void {
        if (!active) return
        const source = sourceId, target = targetId, insertAfter = after
        savedScroll = Qt.point(view.contentX, view.contentY)
        cancel()
        if (library.ordering && target > 0 && source !== target) {
            restorePending = true
            library.movePost(source, target, insertAfter)
        }
    }
    function restoreViewport(): void {
        if (!restorePending || !visible || library.busy || library.loadingPost || library.collectionLoading) return
        Qt.callLater(function() {
            if (!order.restorePending || !order.visible || order.library.busy || order.library.loadingPost || order.library.collectionLoading) return
            order.view.contentX = Math.max(0, Math.min(order.savedScroll.x, order.view.contentWidth - order.width))
            order.view.contentY = Math.max(0, Math.min(order.savedScroll.y, order.view.contentHeight - order.height))
            order.restorePending = false
        })
    }
    DragHandler {
        id: handler
        target: null
        enabled: order.library.ordering && order.visible
        acceptedButtons: Qt.LeftButton
        onActiveChanged: {
            if (active) order.start(centroid.pressPosition)
            else Qt.callLater(function() { if (!handler.active) order.finish() })
        }
        onTranslationChanged: if (active && order.active) { order.cursor = centroid.position; order.updateTarget() }
        onCanceled: order.cancel()
    }
    HoverHandler { enabled: order.library.ordering; cursorShape: order.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
    Shortcut { sequence: "Esc"; enabled: order.active; onActivated: order.cancel() }
    onVisibleChanged: if (!visible) cancel()
    Connections {
        target: order.library
        function onOrderingChanged() { if (!order.library.ordering) order.cancel() }
        function onSearchChanged() { order.cancel(); order.restorePending = false }
        function onViewChanged() { order.cancel(); order.restorePending = false }
        function onStateChanged() { if (order.library.busy || order.library.importing) order.cancel(); order.restoreViewport() }
        function onPostCountChanged() { order.restoreViewport() }
        function onSelectedPostChanged() { order.restoreViewport() }
        function onGridPageChanged() { order.restoreViewport() }
        function onViewportRestoreCancelled() { order.restorePending = false }
    }
    Timer {
        interval: 30
        repeat: true
        running: order.active
        onTriggered: {
            const point = order.horizontal ? order.cursor.x : order.cursor.y
            const edge = order.horizontal ? order.width : order.height
            if (order.cursor.x < 0 || order.cursor.y < 0 || order.cursor.x >= order.width || order.cursor.y >= order.height) return
            const delta = point < Theme.orderScrollMargin ? -Theme.orderScrollStep : point > edge - Theme.orderScrollMargin ? Theme.orderScrollStep : 0
            if (order.horizontal) order.view.contentX = Math.max(0, Math.min(order.view.contentWidth - order.width, order.view.contentX + delta))
            else order.view.contentY = Math.max(0, Math.min(order.view.contentHeight - order.height, order.view.contentY + delta))
            order.updateTarget()
        }
    }
    Rectangle {
        visible: order.active && order.targetId > 0 && order.targetId !== order.sourceId
        x: order.insertion.x; y: order.insertion.y
        width: order.insertion.width; height: order.insertion.height
        color: Theme.accent
    }
    Image {
        visible: order.active
        x: order.cursor.x + Theme.pageMargin; y: order.cursor.y + Theme.pageMargin
        width: Theme.orderPreviewSize; height: Theme.orderPreviewSize
        source: order.active ? order.thumbnail : ""
        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio); sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        opacity: 0.75
    }
}
