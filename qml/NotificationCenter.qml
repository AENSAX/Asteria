pragma ComponentBehavior: Bound

import QtQuick
import Asteria

Item {
    id: center
    property real maximumHeight: 480
    readonly property int count: entries.count
    property bool actionsEnabled: true
    signal actionRequested(string taskId, string action)
    signal detailsRequested(string titleText, string messageText, string details)

    implicitWidth: 360
    height: Math.min(maximumHeight, noticeColumn.implicitHeight)
    visible: entries.count > 0

    ListModel { id: entries; objectName: "taskEntries" }

    function indexOf(taskId) {
        for (let i = 0; i < entries.count; ++i)
            if (entries.get(i).taskId === taskId) return i
        return -1
    }

    function beginTask(taskId, titleText, total, actionList) {
        const index = indexOf(taskId)
        if (index >= 0) entries.remove(index)
        entries.append({taskId: taskId, titleText: titleText, messageText: "", details: "",
                        severity: "info", runningTask: true, processed: 0,
                        total: Math.max(0, total), expiresAt: 0, actionsJson: JSON.stringify(actionList || [])})
        trimCompleted()
        revealNewest()
    }

    function updateTask(taskId, processed, total) {
        const index = indexOf(taskId)
        if (index < 0 || !entries.get(index).runningTask) return
        entries.setProperty(index, "total", Math.max(0, total))
        entries.setProperty(index, "processed", Math.max(0, Math.min(processed, Math.max(0, total))))
    }

    function finishTask(taskId, messageText, severity, details, actionList) {
        const index = indexOf(taskId)
        if (index < 0) return
        entries.setProperty(index, "runningTask", false)
        entries.setProperty(index, "messageText", messageText)
        entries.setProperty(index, "severity", severity || "success")
        entries.setProperty(index, "details", details || "")
        entries.setProperty(index, "actionsJson", JSON.stringify(actionList || []))
        entries.setProperty(index, "expiresAt", severity === "error" || severity === "warning" || (actionList || []).length > 0 ? 0 : Date.now() + 6000)
        trimCompleted()
        revealNewest()
    }
    function updateTaskMessage(taskId, messageText) {
        const index = indexOf(taskId)
        if (index >= 0 && entries.get(index).runningTask) entries.setProperty(index, "messageText", messageText)
    }

    function notify(titleText, messageText, severity) {
        const taskId = "notice-" + Date.now() + "-" + (++serial)
        beginTask(taskId, titleText, 0)
        finishTask(taskId, messageText, severity || "info", "")
        return taskId
    }

    function dismiss(taskId) {
        const index = indexOf(taskId)
        if (index >= 0) entries.remove(index)
    }

    function trimCompleted() {
        let completed = 0
        for (let i = entries.count - 1; i >= 0; --i) {
            if (!entries.get(i).runningTask && ++completed > 3)
                entries.remove(i)
        }
    }

    function expire() {
        const now = Date.now()
        for (let i = entries.count - 1; i >= 0; --i) {
            const entry = entries.get(i)
            const card = repeater.itemAt(i)
            if (entry.expiresAt > 0 && now >= entry.expiresAt) {
                if (card && card.hovered)
                    entries.setProperty(i, "expiresAt", now + 1000)
                else
                    entries.remove(i)
            }
        }
    }

    function clear() { entries.clear() }
    function revealNewest() {
        Qt.callLater(function() {
            noticeViewport.contentY = Math.max(0, noticeViewport.contentHeight - noticeViewport.height)
        })
    }
    property int serial: 0

    Timer {
        interval: 500
        repeat: true
        running: entries.count > 0
        onTriggered: center.expire()
    }

    UiScrollView {
        id: noticeScroll
        anchors.fill: parent
        clip: true
        Flickable {
            id: noticeViewport
            objectName: "noticeViewport"
            contentWidth: width
            contentHeight: noticeColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            onContentHeightChanged: center.revealNewest()
            onHeightChanged: center.revealNewest()
            Column {
                id: noticeColumn
                width: noticeViewport.width
                spacing: 8
                Repeater {
                    id: repeater
                    model: entries
                    NotificationCard {
                        width: noticeColumn.width
                        actionsEnabled: center.actionsEnabled
                        onActionRequested: action => center.actionRequested(taskId, action)
                        onDismissed: center.dismiss(taskId)
                        onDetailsRequested: center.detailsRequested(titleText, messageText, details)
                    }
                }
            }
        }
    }
}
