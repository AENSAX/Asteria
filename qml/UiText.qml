import QtQuick
import QtQuick.Window
import Asteria

Text {
    id: label

    color: Theme.text
    font.family: Theme.uiFontFamily
    font.pixelSize: Theme.textSize
    font.hintingPreference: Font.PreferFullHinting
    renderType: Text.NativeRendering
    textFormat: Text.PlainText

    readonly property real rasterScale: Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1
    // Track translated ancestors explicitly, including moving notification cards.
    // The UI does not scale/rotate text; this excludes our own corrective transform.
    readonly property point unalignedOrigin: {
        let originX = x
        let originY = y
        let ancestor = parent
        while (ancestor) {
            originX += ancestor.x
            originY += ancestor.y
            ancestor = ancestor.parent
        }
        return Qt.point(originX, originY)
    }
    readonly property real horizontalTextOffset: effectiveHorizontalAlignment === Text.AlignHCenter
                                                 ? (width - contentWidth) / 2
                                                 : effectiveHorizontalAlignment === Text.AlignRight
                                                   ? width - contentWidth - rightPadding : leftPadding
    readonly property real glyphOriginX: unalignedOrigin.x + horizontalTextOffset
    readonly property real glyphBaselineY: unalignedOrigin.y + baselineOffset

    // At 125/150/175% DPI, a logical-pixel center can lie between physical pixels.
    transform: Translate {
        x: Math.round(label.glyphOriginX * label.rasterScale) / label.rasterScale - label.glyphOriginX
        y: Math.round(label.glyphBaselineY * label.rasterScale) / label.rasterScale - label.glyphBaselineY
    }
}
