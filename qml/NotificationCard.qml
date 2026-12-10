pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Rectangle {
    id: card
    required property string taskId
    required property string titleText
    required property string messageText
    required property string details
    required property string actionsJson
    property bool actionsEnabled: true
    signal actionRequested(string action)
    required property string severity
    required property bool runningTask
    required property int processed
    required property int total
    objectName: taskId
    readonly property bool hovered: hover.hovered
    signal dismissed()
    signal detailsRequested()

    implicitHeight: content.implicitHeight + 24
    height: implicitHeight
    radius: 3
    color: Theme.surfaceBackground
    border.width: 1
    border.color: Theme.inputBorder

    NumberAnimation on x {
        from: card.width + 16
        to: 0
        duration: 180
        easing.type: Easing.OutCubic
        running: true
    }
    HoverHandler { id: hover }

    ColumnLayout {
        id: content
        x: 12
        y: 12
        width: parent.width - 24
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            UiText {
                Layout.fillWidth: true
                text: card.titleText
                color: card.severity === "error" ? Theme.errorText
                                                : card.severity === "warning" ? Theme.warningText : Theme.text
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
            UiText {
                visible: card.runningTask && card.total > 0
                text: card.processed + " / " + card.total
                color: Theme.mutedText
            }
            UiButton {
                implicitWidth: implicitContentWidth + 8
                implicitHeight: Math.max(24, Theme.controlHeight - 4)
                text: qsTr("关闭")
                Accessible.name: qsTr("关闭提示")
                onClicked: card.dismissed()
            }
        }

        UiText {
            Layout.fillWidth: true
            visible: text.length > 0
            text: card.messageText
            color: Theme.text
            wrapMode: Text.Wrap
        }

        ProgressBar {
            Layout.fillWidth: true
            implicitHeight: 4
            visible: card.runningTask
            from: 0
            to: Math.max(1, card.total)
            value: card.processed
            indeterminate: card.total <= 0
            palette.dark: Theme.link
            palette.midlight: Theme.progressTrack
        }

        Flow {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            spacing: 8
            Repeater {
                model: JSON.parse(card.actionsJson)
                delegate: UiButton {
                    required property var modelData
                    implicitWidth: implicitContentWidth + 8
                    text: modelData.label
                    enabled: card.actionsEnabled || (card.runningTask && (modelData.id === "cancel-export" || modelData.id === "cancel-transfer" || modelData.id === "cancel-ai"))
                    onClicked: card.actionRequested(modelData.id)
                }
            }
        }
        UiButton {
            visible: card.details.length > 0
            text: qsTr("详情")
            onClicked: card.detailsRequested()
        }
    }
}
