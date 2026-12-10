pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: picker
    required property color initialColor
    property real hue: initialColor.hsvHue >= 0 ? initialColor.hsvHue : 0
    property real saturation: initialColor.hsvSaturation
    property real brightness: initialColor.hsvValue
    property color parsedColor: initialColor
    readonly property color selectedColor: Qt.hsva(hue, saturation, brightness, 1)
    readonly property bool acceptable: hex.acceptableInput
    property bool ready: false
    signal previewed(color value)
    Component.onCompleted: ready = true
    onSelectedColorChanged: if (ready) previewed(selectedColor)
    implicitHeight: 250 + Theme.controlHeight

    function applyHex(value: string): void {
        parsedColor = value
        if (parsedColor.hsvHue >= 0) hue = parsedColor.hsvHue
        saturation = parsedColor.hsvSaturation
        brightness = parsedColor.hsvValue
    }
    function clamp(value: real): real { return Math.max(0, Math.min(1, value)) }

    Rectangle {
        id: spectrum
        objectName: "colorSpectrum"
        anchors.left: parent.left
        anchors.right: parent.right
        height: 200
        color: Qt.hsva(picker.hue, 1, 1, 1)
        activeFocusOnTab: true
        Accessible.role: Accessible.Slider
        Accessible.name: qsTr("饱和度与明度")
        Keys.onLeftPressed: picker.saturation = picker.clamp(picker.saturation - 0.01)
        Keys.onRightPressed: picker.saturation = picker.clamp(picker.saturation + 0.01)
        Keys.onUpPressed: picker.brightness = picker.clamp(picker.brightness + 0.01)
        Keys.onDownPressed: picker.brightness = picker.clamp(picker.brightness - 0.01)
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "white" }
                GradientStop { position: 1; color: "#00ffffff" }
            }
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "#00000000" }
                GradientStop { position: 1; color: "black" }
            }
        }
        Rectangle {
            x: picker.saturation * spectrum.width - width / 2
            y: (1 - picker.brightness) * spectrum.height - height / 2
            width: 10
            height: 10
            radius: 5
            color: "transparent"
            border.color: "white"
            border.width: 2
            Rectangle {
                anchors.fill: parent
                anchors.margins: -1
                color: "transparent"
                radius: 6
                border.color: "#80000000"
            }
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            function updateColor(mouse: MouseEvent): void {
                picker.saturation = picker.clamp(mouse.x / spectrum.width)
                picker.brightness = picker.clamp(1 - mouse.y / spectrum.height)
            }
            onPressed: mouse => { spectrum.forceActiveFocus(); updateColor(mouse) }
            onPositionChanged: mouse => { if (pressed) updateColor(mouse) }
        }
    }

    Slider {
        id: hueSlider
        objectName: "colorHue"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: spectrum.bottom
        anchors.topMargin: 12
        height: 18
        from: 0
        to: 1
        stepSize: 0.01
        value: picker.hue
        Accessible.name: qsTr("色相")
        onMoved: picker.hue = value
        background: Rectangle {
            y: 2
            width: hueSlider.width
            height: 14
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ff0000" }
                GradientStop { position: 1/6; color: "#ffff00" }
                GradientStop { position: 2/6; color: "#00ff00" }
                GradientStop { position: 3/6; color: "#00ffff" }
                GradientStop { position: 4/6; color: "#0000ff" }
                GradientStop { position: 5/6; color: "#ff00ff" }
                GradientStop { position: 1; color: "#ff0000" }
            }
        }
        handle: Rectangle {
            x: hueSlider.visualPosition * (hueSlider.width - width)
            width: 5
            height: 18
            color: "transparent"
            border.width: 2
            border.color: "white"
        }
    }
    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.controlHeight
        spacing: 10
        Rectangle {
            implicitWidth: 36
            implicitHeight: Theme.controlHeight
            color: picker.selectedColor
            border.color: Theme.inputBorder
        }
        UiText { text: "HEX"; color: Theme.mutedText }
        UiTextField {
            id: hex
            objectName: "pickerHex"
            Layout.preferredWidth: Math.max(110, Theme.textSize * 5.5 + 12)
            Layout.preferredHeight: Theme.controlHeight
            text: picker.selectedColor.toString().toUpperCase()
            validator: RegularExpressionValidator { regularExpression: /^#[0-9a-fA-F]{6}$/ }
            onTextEdited: { if (acceptableInput) picker.applyHex(text) }
            Accessible.name: qsTr("HEX 颜色")
        }
        Item { Layout.fillWidth: true }
        UiText {
            text: Math.round(picker.selectedColor.r * 255) + "  " + Math.round(picker.selectedColor.g * 255)
                  + "  " + Math.round(picker.selectedColor.b * 255)
            color: Theme.mutedText
        }
    }
}
