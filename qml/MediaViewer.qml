pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import Asteria

Item {
    id: viewer
    required property var post
    property real pixelRatio: Screen.devicePixelRatio
    property bool originalSize: false
    property bool fitOnly: false
    property bool dragEnabled: false
    property color imageOverlayColor: "transparent"
    property real imageOverlayOpacity: 0
    signal externalDragRequested()
    signal externalDragReleased()
    readonly property int imageStatus: {
        if (isVideo) return Image.Ready
        if (post.animated) {
            const animation = imageLoader.item as AnimatedImage
            return animation ? animation.status : Image.Null
        }
        const image = imageLoader.item as Image
        return image ? image.status : Image.Null
    }
    readonly property bool isVideo: String(post.mimeType || "").startsWith("video/")
    readonly property real nativeWidth: (post.imageWidth || 1) / Math.max(1, pixelRatio)
    readonly property real nativeHeight: (post.imageHeight || 1) / Math.max(1, pixelRatio)
    readonly property bool oversized: !isVideo && (nativeWidth > width || nativeHeight > height)
    readonly property bool showOriginalButton: oversized && !fitOnly
    readonly property real fitScale: Math.max(0, Math.min(viewport.width / nativeWidth, viewport.height / nativeHeight))
    readonly property real displayWidth: originalSize ? nativeWidth : nativeWidth * fitScale
    readonly property real displayHeight: originalSize ? nativeHeight : nativeHeight * fitScale
    readonly property size decodeSize: originalSize ? Qt.size(0, 0)
        : Qt.size(Math.max(1, Math.min(post.imageWidth || 1, Math.ceil(displayWidth * pixelRatio))),
                  Math.max(1, Math.min(post.imageHeight || 1, Math.ceil(displayHeight * pixelRatio))))
    signal errorOccurred(string message)

    onPostChanged: resetView()
    onFitOnlyChanged: { if (fitOnly) originalSize = false }
    onOversizedChanged: { if (!oversized) originalSize = false }
    onOriginalSizeChanged: resetScroll()

    function captureViewport(): var { return {original: originalSize, x: viewport.contentX, y: viewport.contentY} }
    function restoreViewport(state: var): void {
        if (!state) return
        originalSize = !!state.original && !fitOnly && oversized
        Qt.callLater(function() {
            viewport.contentX = Math.max(0, Math.min(state.x, viewport.contentWidth - viewport.width))
            viewport.contentY = Math.max(0, Math.min(state.y, viewport.contentHeight - viewport.height))
        })
    }
    function resetScroll(): void {
        viewport.contentX = 0
        viewport.contentY = 0
    }
    function resetView(): void {
        originalSize = false
        resetScroll()
    }

    Flickable {
        id: viewport
        readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: viewport; wheelEnabled: viewer.originalSize }
        objectName: "imageViewport"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        // Reserve the same space while this viewer is the hidden decoding buffer.
        height: Math.max(0, viewer.height - (viewer.showOriginalButton ? originalButton.height + 8 : 0))
        visible: !viewer.isVideo
        clip: true
        contentWidth: Math.max(width, viewer.displayWidth)
        contentHeight: Math.max(height, viewer.displayHeight)
        interactive: viewer.originalSize
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

        Loader {
            id: imageLoader
            objectName: "fullImageLoader"
            x: Math.max(0, (viewport.width - width) / 2)
            y: Math.max(0, (viewport.height - height) / 2)
            width: Math.max(1, viewer.displayWidth)
            height: Math.max(1, viewer.displayHeight)
            active: !viewer.isVideo && !!viewer.post.mediaUrl && viewport.width > 0 && viewport.height > 0
            sourceComponent: viewer.post.animated ? animatedPicture : stillPicture
            Rectangle {
                objectName: "mediaImageOverlay"
                anchors.fill: parent
                z: 1
                color: viewer.imageOverlayColor
                opacity: viewer.imageOverlayOpacity
                visible: viewer.imageOverlayOpacity > 0 && viewer.imageStatus === Image.Ready
            }
            DragHandler {
                target: null
                enabled: viewer.dragEnabled && !viewer.originalSize
                acceptedButtons: Qt.LeftButton
                onActiveChanged: {
                    if (active) viewer.externalDragRequested()
                    else viewer.externalDragReleased()
                }
            }
        }
    }

    Component {
        id: stillPicture
        Image {
            objectName: "fullImage"
            source: viewer.post.mediaUrl || ""
            sourceSize.width: viewer.decodeSize.width
            sourceSize.height: viewer.decodeSize.height
            asynchronous: true
            cache: false
            autoTransform: true
            fillMode: Image.PreserveAspectFit
            onStatusChanged: {
                if (status === Image.Error)
                    viewer.errorOccurred(qsTr("无法读取图片，请检查库内文件是否完整。"))
            }
        }
    }

    Component {
        id: animatedPicture
        AnimatedImage {
            objectName: "animatedImage"
            source: viewer.post.mediaUrl || ""
            asynchronous: true
            cache: false
            playing: viewer.visible
            fillMode: Image.PreserveAspectFit
            onStatusChanged: {
                if (status === Image.Error)
                    viewer.errorOccurred(qsTr("无法读取动图，请检查库内文件是否完整。"))
            }
        }
    }

    UiButton {
        id: originalButton
        objectName: "originalSizeButton"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: viewer.showOriginalButton
        text: viewer.originalSize ? qsTr("适应窗口") : qsTr("显示原图")
        onClicked: viewer.originalSize = !viewer.originalSize
    }

    Loader {
        anchors.fill: parent
        active: viewer.isVideo
        sourceComponent: Component {
            VideoViewer {
                source: viewer.post.mediaUrl || ""
                onErrorOccurred: message => viewer.errorOccurred(message)
            }
        }
    }
}
