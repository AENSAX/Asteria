pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: panel
    required property AppearanceSettings appearance
    required property LibraryController library
    property var previewPost: ({})
    UiScrollView {
        id: viewport
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

    ColumnLayout {
        width: viewport.availableWidth
        spacing: 20
        RowLayout {
        Layout.fillWidth: true
        spacing: 16
        UiText {
            text: qsTr("每页文件数")
            color: Theme.text
        }
        UiTextField {
            objectName: "gridPageSizeInput"
            Layout.preferredWidth: Math.max(96, Theme.textSize * 5)
            Layout.preferredHeight: Theme.controlHeight
            text: String(panel.appearance.gridPageSize)
            validator: IntValidator {
                bottom: panel.appearance.minimumGridPageSize
                top: panel.appearance.maximumGridPageSize
            }
            onEditingFinished: {
                if (acceptableInput) panel.appearance.setGridPageSize(Number(text))
                text = Qt.binding(function() { return String(panel.appearance.gridPageSize) })
            }
            Accessible.name: qsTr("每页文件数")
        }
        Item { Layout.fillWidth: true }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            UiText { text: qsTr("缩略图大小") }
            Slider {
                id: sizeSlider
                objectName: "thumbnailSizeSlider"
                Layout.fillWidth: true
                Layout.minimumWidth: 60
                Layout.maximumWidth: 160
                from: panel.appearance.minimumThumbnailSize
                to: panel.appearance.maximumThumbnailSize
                stepSize: 1
                value: panel.appearance.thumbnailSize
                onMoved: {
                    panel.appearance.previewThumbnailSize(Math.round(value))
                    if (!pressed) panel.appearance.setThumbnailSize(Math.round(value))
                }
                onPressedChanged: if (!pressed) panel.appearance.setThumbnailSize(Math.round(value))
                background: Rectangle {
                    x: sizeSlider.leftPadding
                    y: sizeSlider.topPadding + sizeSlider.availableHeight / 2 - 1
                    width: sizeSlider.availableWidth; height: 2
                    color: Theme.inputBorder
                }
                handle: Rectangle {
                    x: sizeSlider.leftPadding + sizeSlider.visualPosition * (sizeSlider.availableWidth - width)
                    y: sizeSlider.topPadding + sizeSlider.availableHeight / 2 - height / 2
                    width: 8; height: 14; color: Theme.link
                }
            }
            UiTextField {
                objectName: "thumbnailSizeInput"
                Layout.preferredWidth: Math.max(64, Theme.textSize * 3 + 12)
                text: String(panel.appearance.thumbnailSize)
                validator: IntValidator { bottom: panel.appearance.minimumThumbnailSize; top: panel.appearance.maximumThumbnailSize }
                onTextEdited: if (acceptableInput) panel.appearance.previewThumbnailSize(Number(text))
                onEditingFinished: {
                    panel.appearance.setThumbnailSize(acceptableInput ? Number(text) : panel.appearance.thumbnailSize)
                    text = Qt.binding(function() { return String(panel.appearance.thumbnailSize) })
                }
                Accessible.name: qsTr("缩略图大小")
            }
            Item { Layout.fillWidth: true }
        }
        PostThumbnail {
            visible: !!panel.previewPost.postId
            Layout.preferredWidth: panel.appearance.thumbnailSize + 12
            Layout.preferredHeight: panel.appearance.thumbnailSize + 12
            postId: panel.previewPost.postId || 0
            fileName: panel.previewPost.fileName || ""
            thumbnailUrl: panel.previewPost.thumbnailUrl || ""
            rating: panel.previewPost.rating || "general"
            trashed: !!panel.previewPost.trashed
            dragEnabled: panel.library.ready && !panel.library.ordering
            onExternalDragRequested: panel.library.startExternalDrag(postId, false)
            onExternalDragReleased: panel.library.endExternalDragGesture()
        }
        Item { Layout.fillHeight: true }
    }
    }
}
