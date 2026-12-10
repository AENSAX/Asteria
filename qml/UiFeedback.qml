pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import Asteria

QtObject {
    id: feedback
    required property Window ownerWindow
    property bool taskActionsEnabled: true
    property bool editReminderVisible: false
    property string editReminderTitle: ""
    property bool editReminderDismissed: false
    signal editResumeRequested()
    signal taskActionRequested(string taskId, string action)
    onEditReminderVisibleChanged: if (!editReminderVisible) editReminderDismissed = false

    readonly property ModalWindow modal: ModalWindow {
        ownerWindow: feedback.ownerWindow
    }
    readonly property NotificationCenter notifications: NotificationCenter {
        actionsEnabled: feedback.taskActionsEnabled
        onActionRequested: (taskId, action) => feedback.taskActionRequested(taskId, action)
        parent: feedback.ownerWindow.contentItem
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: 16
        width: Math.min(360, parent.width - 32)
        maximumHeight: Math.max(0, parent.height - Theme.titleBarHeight - Theme.secondaryMenuBarHeight - 32
                                - (feedback.editReminder.active ? feedback.editReminder.height + 8 : 0))
        z: 100
        onDetailsRequested: (titleText, messageText, details) => feedback.showMessage(titleText, messageText, details)
    }
    readonly property Loader editReminder: Loader {
        parent: feedback.ownerWindow.contentItem
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 16
        anchors.bottomMargin: feedback.notifications.visible ? feedback.notifications.height + 24 : 16
        width: Math.min(360, parent.width - 32)
        z: 100
        active: feedback.editReminderVisible && !feedback.editReminderDismissed
        sourceComponent: NotificationCard {
            taskId: "edit-reminder"
            titleText: feedback.editReminderTitle
            messageText: ""
            details: ""
            actionsJson: JSON.stringify([{id: "resume-edit", label: qsTr("继续编辑")}])
            actionsEnabled: !feedback.modal.visible
            severity: "info"
            runningTask: false
            processed: 0
            total: 0
            onActionRequested: feedback.editResumeRequested()
            onDismissed: feedback.editReminderDismissed = true
        }
    }

    function confirm(titleText, message, accepted, rejected) {
        modal.openConfirmation(titleText, message, accepted, rejected)
    }

    function showMessage(titleText, message, details) {
        modal.openMessage(titleText, message, details)
    }

    function notify(titleText, message, severity) {
        return notifications.notify(titleText, message, severity)
    }
    function pickColor(titleText, initialColor, accepted, previewed, finished) {
        modal.openColorPicker(titleText, initialColor, accepted, previewed, finished)
    }

    function shutdown() {
        editReminderDismissed = true
        notifications.clear()
        modal.dismissAll()
    }
}
