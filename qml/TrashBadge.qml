import QtQuick
import Asteria

Item {
    id: badge
    implicitWidth: 22
    implicitHeight: 22
    width: implicitWidth
    height: implicitHeight
    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("回收站")
    Canvas {
        anchors.fill: parent
        id: icon
        readonly property color ink: Theme.mutedText
        onInkChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = ink
            ctx.lineWidth = 1.5
            ctx.lineCap = "round"
            const x = Math.round((width - 12) / 2), y = Math.round((height - 14) / 2)
            ctx.beginPath()
            ctx.moveTo(x, y + 3); ctx.lineTo(x + 12, y + 3)
            ctx.moveTo(x + 4, y + 3); ctx.lineTo(x + 4, y + 1); ctx.lineTo(x + 8, y + 1); ctx.lineTo(x + 8, y + 3)
            ctx.moveTo(x + 1.5, y + 5); ctx.lineTo(x + 2.5, y + 13); ctx.lineTo(x + 9.5, y + 13); ctx.lineTo(x + 10.5, y + 5)
            ctx.moveTo(x + 4.5, y + 6); ctx.lineTo(x + 4.5, y + 10)
            ctx.moveTo(x + 7.5, y + 6); ctx.lineTo(x + 7.5, y + 10)
            ctx.stroke()
        }
    }
}
