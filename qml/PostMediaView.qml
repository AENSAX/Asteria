pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import Asteria

Item {
    id: view
    required property var post
    required property bool fitOnly
    required property bool dragEnabled
    property color imageOverlayColor: "transparent"
    property real imageOverlayOpacity: 0
    signal externalDragRequested(var file)
    signal externalDragReleased()
    signal errorOccurred(string message)

    property Slot front: first
    readonly property Slot back: front === first ? second : first
    readonly property bool currentFile: matches(front.file) && front.frame !== null
    readonly property bool waiting: !currentFile || (front.frame.imageStatus !== Image.Ready
                                                     && front.frame.imageStatus !== Image.Error)

    function matches(file: var): bool {
        return !!file && !!post && file.postId === post.postId
                && String(file.mediaUrl) === String(post.mediaUrl)
    }

    function synchronize(): void {
        if (!first || !second || !front) return
        if (!post?.mediaUrl || matches(front.file)) {
            back.file = null
        } else if (!matches(back.file)) {
            back.file = post
        }
        // A video owns an audio output. Stop it as soon as navigation leaves it.
        if (front.frame && front.frame.isVideo && !matches(front.file)) front.file = null
        updateOverlays()
        settle()
    }

    function updateOverlays(): void {
        // Keep the visible file's exclusion state while the next file decodes.
        if (first && matches(first.file)) first.overlayOpacity = imageOverlayOpacity
        if (second && matches(second.file)) second.overlayOpacity = imageOverlayOpacity
    }
    onImageOverlayOpacityChanged: updateOverlays()

    function settle(): void {
        if (!back || !matches(back.file) || !back.frame) return
        const status = back.frame.imageStatus
        if (status !== Image.Ready && status !== Image.Error) return
        const previous = front
        front = back
        previous.file = null
    }

    function captureViewport(): var {
        return currentFile ? front.frame.captureViewport() : null
    }
    function restoreViewport(state: var): void {
        const slot = matches(front.file) ? front : back
        if (matches(slot.file) && slot.frame) slot.frame.restoreViewport(state)
    }
    onPostChanged: synchronize()
    Component.onCompleted: synchronize()

    component Slot: Loader {
        id: slot
        property var file: null
        property real overlayOpacity: 0
        readonly property MediaViewer frame: item as MediaViewer
        anchors.fill: parent
        active: file !== null
        visible: view.front === slot
        enabled: visible
        sourceComponent: Component {
            MediaViewer {
                width: slot.width
                height: slot.height
                post: slot.file || ({})
                fitOnly: view.fitOnly
                dragEnabled: view.dragEnabled && slot.enabled
                imageOverlayColor: view.imageOverlayColor
                imageOverlayOpacity: slot.overlayOpacity
                onExternalDragRequested: view.externalDragRequested(slot.file)
                onExternalDragReleased: view.externalDragReleased()
                onImageStatusChanged: Qt.callLater(view.settle)
                onErrorOccurred: message => { if (view.matches(slot.file)) view.errorOccurred(message) }
            }
        }
    }
    Slot { id: first }
    Slot { id: second }
    Timer {
        id: delay
        interval: 200
        running: view.waiting
    }
    BusyIndicator {
        anchors.centerIn: parent
        visible: view.waiting && !delay.running
        running: visible
        width: 28
        height: 28
    }
}
