import QtQuick
import Asteria

Item {
    id: behavior
    required property Flickable view
    property bool wheelEnabled: true
    // Qt 6.5 pointer handlers need an Item owner, even when reparented.
    parent: view

    // ScrollView can disable mouse flicking while still accepting wheel input.
    readonly property Binding velocityLimit: Binding {
        target: behavior.view
        property: "maximumFlickVelocity"
        value: 0
    }
    readonly property Binding bounds: Binding {
        target: behavior.view
        property: "boundsBehavior"
        value: Flickable.StopAtBounds
    }
    readonly property Connections motion: Connections {
        target: behavior.view
        function onFlickStarted(): void { behavior.view.cancelFlick() }
    }

    function scroll(event: WheelEvent, horizontal: bool): void {
        const viewport = view
        viewport.cancelFlick()
        // Touchpads may keep sending momentum after the fingers have stopped.
        if (event.phase === Qt.ScrollMomentum) return
        const pixel = horizontal ? event.pixelDelta.x : event.pixelDelta.y
        const angle = horizontal ? event.angleDelta.x : event.angleDelta.y
        const delta = pixel !== 0 ? pixel : angle / 120 * Theme.wheelStep
        if (delta === 0) return
        const minX = viewport.originX - viewport.leftMargin
        const minY = viewport.originY - viewport.topMargin
        const maxX = Math.max(minX, viewport.originX + viewport.contentWidth - viewport.width + viewport.rightMargin)
        const maxY = Math.max(minY, viewport.originY + viewport.contentHeight - viewport.height + viewport.bottomMargin)
        const useX = horizontal || ((event.modifiers & Qt.ShiftModifier) !== 0 && maxX > minX)
                     || (maxY <= minY && maxX > minX)
        if (useX) viewport.contentX = Math.max(minX, Math.min(maxX, viewport.contentX - delta))
        else viewport.contentY = Math.max(minY, Math.min(maxY, viewport.contentY - delta))
    }

    // Separate axes also accept devices that send purely horizontal events.
    readonly property WheelHandler verticalWheel: WheelHandler {
        parent: behavior.view
        target: null
        enabled: behavior.wheelEnabled
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Vertical
        onWheel: event => behavior.scroll(event, false)
    }
    readonly property WheelHandler horizontalWheel: WheelHandler {
        parent: behavior.view
        target: null
        enabled: behavior.wheelEnabled
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Horizontal
        onWheel: event => behavior.scroll(event, true)
    }
}
