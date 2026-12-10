pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import Asteria

Item {
    id: bar

    required property Window targetWindow
    required property string activeSection
    required property int dragThreshold
    readonly property bool maximized: targetWindow.visibility === Window.Maximized

    signal sectionSelected(string section)
    signal moveRequested()

    height: Theme.titleBarHeight

    Rectangle {
        anchors.fill: parent
        color: Theme.titleBarBackground
    }

    function toggleMaximized(): void {
        if (maximized)
            targetWindow.showNormal()
        else
            targetWindow.showMaximized()
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        property point pressPosition

        onPressed: mouse => pressPosition = Qt.point(mouse.x, mouse.y)
        onPositionChanged: mouse => {
            if (pressed && Math.abs(mouse.x - pressPosition.x)
                        + Math.abs(mouse.y - pressPosition.y) >= bar.dragThreshold)
                bar.moveRequested()
        }
        onDoubleClicked: bar.toggleMaximized()
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 8
        height: parent.height
        spacing: 6

        Repeater {
            model: [qsTr("帖子"), qsTr("导入"), qsTr("画师"), qsTr("标签"), qsTr("设置")]

            NavigationLink {
                required property string modelData
                height: bar.height
                text: modelData
                selected: bar.activeSection === modelData
                onClicked: bar.sectionSelected(modelData)
            }
        }
    }

    Row {
        anchors.right: parent.right
        height: parent.height

        CaptionButton {
            height: bar.height
            operation: "minimize"
            text: qsTr("最小化")
            onClicked: bar.targetWindow.showMinimized()
        }

        CaptionButton {
            height: bar.height
            operation: "maximize"
            restored: bar.maximized
            text: bar.maximized ? qsTr("还原") : qsTr("最大化")
            onClicked: bar.toggleMaximized()
        }

        CaptionButton {
            height: bar.height
            operation: "close"
            text: qsTr("收起到托盘")
            onClicked: bar.targetWindow.close()
        }
    }
}
