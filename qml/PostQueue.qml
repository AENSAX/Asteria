pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

RowLayout {
    id: queue
    required property LibraryController library
    readonly property bool orderDragActive: orderDrag.active
    function captureViewport(): real { return strip.contentX }
    function restoreViewport(x: real): void {
        Qt.callLater(function() { strip.contentX = Math.max(0, Math.min(x, strip.contentWidth - strip.width)) })
    }
    implicitHeight: 72
    Layout.fillHeight: false
    Layout.minimumHeight: 72
    Layout.maximumHeight: 72
    spacing: 8

    UiButton {
        objectName: "previousPost"
        text: qsTr("上一项")
        enabled: queue.library.hasPrevious && !queue.library.editing && !queue.library.busy
        onClicked: queue.library.moveSelection(-1)
    }
    ListView {
        id: strip
        readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: strip }
        objectName: "postQueue"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 32
        orientation: ListView.Horizontal
        // A hidden queue must not incubate delegates while imports replace the collection.
        model: queue.visible ? queue.library.posts : null
        currentIndex: queue.library.selectedIndex >= 0 && queue.library.selectedIndex < count
                      ? queue.library.selectedIndex : -1
        keyNavigationEnabled: false
        clip: true
        spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        cacheBuffer: 144
        ScrollBar.horizontal: ScrollBar {
            objectName: "queueScrollBar"
            policy: ScrollBar.AsNeeded
            interactive: true
            z: Theme.scrollBarLayer
        }

        function revealCurrent(): void {
            Qt.callLater(function() {
                if (strip.currentIndex >= 0 && strip.currentIndex < strip.count)
                    strip.positionViewAtIndex(strip.currentIndex, ListView.Contain)
            })
        }
        onCurrentIndexChanged: revealCurrent()
        onCountChanged: revealCurrent()
        onWidthChanged: revealCurrent()
        PostOrderDrag { id: orderDrag; library: queue.library; view: strip; horizontal: true }
        delegate: PostThumbnail {
            objectName: "queue-post-" + postId
            width: 68
            height: 64
            selected: queue.library.selectedPostId === postId
            dragEnabled: queue.library.ready && !queue.library.ordering
            onExternalDragRequested: queue.library.startExternalDrag(postId, false)
            onExternalDragReleased: queue.library.endExternalDragGesture()
            onThumbnailNeeded: queue.library.ensureThumbnail(postId)
            onSelectionRequested: queue.library.selectPost(postId)
            onClicked: queue.library.selectPost(postId)
            onDoubleClicked: queue.library.selectPost(postId)
        }
    }
    UiText {
        text: (queue.library.selectedIndex + 1) + " / " + queue.library.postCount
        color: Theme.mutedText
    }
    UiButton {
        objectName: "nextPost"
        text: qsTr("下一项")
        enabled: queue.library.hasNext && !queue.library.editing && !queue.library.busy
        onClicked: queue.library.moveSelection(1)
    }
}
