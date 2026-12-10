pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: panel
    required property AppearanceSettings appearance

    function restoreSizeText(): void {
        sizeInput.text = Qt.binding(function() { return String(panel.appearance.fontPixelSize) })
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            UiText {
                Layout.preferredWidth: 64
                text: qsTr("字体")
                color: Theme.text
            }
            ComboBox {
                id: familyChoice
                objectName: "fontFamilyChoice"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                model: panel.appearance.fontFamilies
                currentIndex: panel.appearance.fontFamilies.indexOf(panel.appearance.fontFamily)
                onActivated: index => {
                    panel.appearance.setFontFamily(textAt(index))
                    currentIndex = Qt.binding(function() {
                        return panel.appearance.fontFamilies.indexOf(panel.appearance.fontFamily)
                    })
                }
                Accessible.name: qsTr("字体")
                hoverEnabled: true
                font.family: Theme.uiFontFamily
                font.pixelSize: Theme.textSize
                font.hintingPreference: Font.PreferFullHinting
                padding: 4
                rightPadding: 24
                contentItem: UiText {
                    text: familyChoice.displayText
                    color: familyChoice.down ? Theme.selectedText : familyChoice.hovered ? Theme.linkHover : Theme.link
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
                indicator: Item {
                    x: familyChoice.width - width - 6
                    y: (familyChoice.height - height) / 2
                    width: 14
                    height: 8
                    Rectangle { x: 1; y: 3; width: 7; height: 1; rotation: 40; color: Theme.link }
                    Rectangle { x: 6; y: 3; width: 7; height: 1; rotation: -40; color: Theme.link }
                }
                background: Rectangle {
                    color: "transparent"
                    border.width: familyChoice.visualFocus ? 1 : 0
                    border.color: Theme.focus
                }
                delegate: UiButton {
                    id: fontOption
                    required property string modelData
                    required property int index
                    implicitWidth: familyChoice.width - 2
                    width: familyChoice.width - 2
                    text: modelData
                    primary: familyChoice.highlightedIndex === index || familyChoice.currentIndex === index
                    contentItem: UiText {
                        text: fontOption.text
                        color: fontOption.primary ? Theme.selectedText
                                                 : fontOption.hovered ? Theme.linkHover : Theme.link
                        font: fontOption.font
                        leftPadding: 8
                        rightPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }
                popup: Popup {
                    y: familyChoice.height
                    width: familyChoice.width
                    height: Math.min(240, Math.max(Theme.controlHeight, contentItem.implicitHeight) + 2)
                    padding: 1
                    contentItem: ListView {
                        id: fontList
                        readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: fontList }
                        clip: true
                        implicitHeight: contentHeight
                        model: familyChoice.delegateModel
                        currentIndex: familyChoice.highlightedIndex
                        highlightMoveDuration: 0
                        boundsBehavior: Flickable.StopAtBounds
                        onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    }
                    background: Rectangle {
                        color: Theme.inputBackground
                        border.color: Theme.inputBorder
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            UiText {
                Layout.preferredWidth: 68
                text: qsTr("字号")
                color: Theme.text
            }
            UiButton {
                objectName: "decreaseFontSize"
                implicitWidth: 28
                text: "−"
                Accessible.name: qsTr("减小字号")
                enabled: panel.appearance.fontPixelSize > panel.appearance.minimumFontPixelSize
                onClicked: { panel.appearance.setFontPixelSize(panel.appearance.fontPixelSize - 1); panel.restoreSizeText() }
            }
            UiTextField {
                id: sizeInput
                objectName: "fontSizeInput"
                Layout.preferredWidth: Math.max(60, Theme.textSize * 3)
                Layout.preferredHeight: Theme.controlHeight
                text: String(panel.appearance.fontPixelSize)
                validator: IntValidator { bottom: panel.appearance.minimumFontPixelSize; top: panel.appearance.maximumFontPixelSize }
                onTextEdited: if (acceptableInput) panel.appearance.setFontPixelSize(Number(text))
                onEditingFinished: panel.restoreSizeText()
                Keys.onUpPressed: { panel.appearance.setFontPixelSize(Math.min(panel.appearance.maximumFontPixelSize, panel.appearance.fontPixelSize + 1)); panel.restoreSizeText() }
                Keys.onDownPressed: { panel.appearance.setFontPixelSize(Math.max(panel.appearance.minimumFontPixelSize, panel.appearance.fontPixelSize - 1)); panel.restoreSizeText() }
                Accessible.name: qsTr("字号")
                horizontalAlignment: TextInput.AlignHCenter
                verticalAlignment: TextInput.AlignVCenter
            }
            UiButton {
                objectName: "increaseFontSize"
                implicitWidth: 28
                text: "+"
                Accessible.name: qsTr("增大字号")
                enabled: panel.appearance.fontPixelSize < panel.appearance.maximumFontPixelSize
                onClicked: { panel.appearance.setFontPixelSize(panel.appearance.fontPixelSize + 1); panel.restoreSizeText() }
            }
            UiText { text: "px"; color: Theme.mutedText }
            Item { Layout.fillWidth: true }
        }
    }
}
