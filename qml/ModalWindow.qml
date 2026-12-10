pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import Asteria

Window {
    id: modal
    required property Window ownerWindow
    property var pendingRequests: []
    property var currentRequest: null
    property bool resolving: false
    property bool shuttingDown: false
    property rect workArea: Qt.rect(0, 0, 1280, 800)
    readonly property bool choosingColor: !!currentRequest && currentRequest.kind === "color"
    readonly property ColorPicker activePicker: colorLoader.item as ColorPicker
    readonly property int headerHeight: Math.max(36, Theme.controlHeight + 8)

    transientParent: ownerWindow
    screen: ownerWindow.screen
    flags: Qt.Dialog | Qt.FramelessWindowHint
    modality: Qt.WindowModal
    visible: false
    color: Theme.windowBackground
    width: Math.min(480, Math.max(240, workArea.width - 32))
    height: headerHeight + 32 + bodyLayout.implicitHeight
    title: currentRequest ? currentRequest.titleText : ""

    function enqueue(request) {
        shuttingDown = false
        pendingRequests = pendingRequests.concat([request])
        if (!currentRequest && !resolving)
            showNext()
    }

    function openMessage(titleText, message, details) {
        enqueue({titleText: titleText, message: message, details: details || "", confirm: false})
    }

    function openConfirmation(titleText, message, accepted, rejected) {
        enqueue({titleText: titleText, message: message, details: "", confirm: true,
                 accepted: accepted, rejected: rejected})
    }
    function openColorPicker(titleText, initialColor, accepted, previewed, finished) {
        enqueue({titleText: titleText, kind: "color", initialColor: initialColor,
                 confirm: true, message: "", details: "", accepted: accepted,
                 previewed: previewed, finished: finished})
    }

    function finishColorPreview(request) {
        // Only discard transient preview state; never commit an unconfirmed request.
        if (request && request.kind === "color" && typeof request.finished === "function")
            request.finished()
    }

    function recenter() {
        workArea = actions.availableGeometry(ownerWindow)
        x = Math.round(Math.max(workArea.x + 16, Math.min(ownerWindow.x + (ownerWindow.width - width) / 2,
                                                       workArea.x + workArea.width - width - 16)))
        y = Math.round(Math.max(workArea.y + 16, Math.min(ownerWindow.y + (ownerWindow.height - height) / 2,
                                                       workArea.y + workArea.height - height - 16)))
    }

    function showNext() {
        if (shuttingDown || currentRequest || pendingRequests.length === 0)
            return
        currentRequest = pendingRequests[0]
        pendingRequests = pendingRequests.slice(1)
        recenter()
        show()
        requestActivate()
        Qt.callLater(function() {
            if (modal.currentRequest)
                (modal.currentRequest.confirm ? cancelButton : acceptButton).forceActiveFocus()
        })
    }

    function resolve(accepted) {
        if (!currentRequest || resolving)
            return
        const request = currentRequest
        if (accepted && choosingColor && (!activePicker || !activePicker.acceptable)) return
        const result = choosingColor && activePicker ? activePicker.selectedColor.toString() : undefined
        resolving = true
        currentRequest = null
        hide()
        try {
            const callback = accepted ? request.accepted : request.rejected
            if (typeof callback === "function")
                callback(result)
        } finally {
            finishColorPreview(request)
            resolving = false
            showNext()
        }
    }

    function dismissAll() {
        const request = currentRequest
        shuttingDown = true
        pendingRequests = []
        currentRequest = null
        hide()
        finishColorPreview(request)
    }

    onHeightChanged: if (visible) recenter()
    onWidthChanged: if (visible) recenter()
    onClosing: close => {
        close.accepted = false
        resolve(false)
    }

    WindowActions { id: actions }
    Shortcut {
        sequence: "Escape"
        context: Qt.WindowShortcut
        enabled: modal.visible
        onActivated: modal.resolve(false)
    }

    Rectangle {
        width: parent.width
        height: modal.headerHeight
        color: Theme.surfaceBackground
        MouseArea {
            anchors.fill: parent
            onPressed: actions.startMove(modal)
        }
        UiText {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.right: closeButton.left
            height: parent.height
            text: modal.title
            color: Theme.text
            font.weight: Font.Bold
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        CaptionButton {
            id: closeButton
            anchors.right: parent.right
            height: parent.height
            operation: "close"
            text: qsTr("关闭")
            onClicked: modal.resolve(false)
        }
    }

    Column {
        id: bodyLayout
        x: 16
        y: modal.headerHeight + 16
        width: parent.width - 32
        spacing: 16

        UiScrollView {
            id: bodyScroll
            width: parent.width
            implicitHeight: Math.min(Math.max(80, modal.workArea.height - 180), 300, bodyColumn.implicitHeight)
            clip: true
            contentWidth: availableWidth
            Column {
                id: bodyColumn
                width: bodyScroll.availableWidth
                spacing: 12
                UiText {
                    width: parent.width
                    text: modal.currentRequest ? modal.currentRequest.message : ""
                    visible: text.length > 0
                    color: Theme.text
                    wrapMode: Text.Wrap
                }
                UiTextArea {
                    width: parent.width
                    visible: text.length > 0
                    text: modal.currentRequest ? modal.currentRequest.details : ""
                    readOnly: true
                    color: Theme.mutedText
                    padding: 0
                }
                Loader {
                    id: colorLoader
                    width: bodyColumn.width
                    active: modal.choosingColor
                    visible: active
                    sourceComponent: Component {
                        ColorPicker {
                            initialColor: modal.choosingColor ? modal.currentRequest.initialColor : Theme.accent
                            onPreviewed: value => {
                                if (modal.choosingColor && !modal.resolving
                                        && typeof modal.currentRequest.previewed === "function")
                                    modal.currentRequest.previewed(value.toString())
                            }
                        }
                    }
                }
            }
        }

        Row {
            anchors.right: parent.right
            spacing: 8
            UiButton {
                id: cancelButton
                visible: modal.currentRequest ? modal.currentRequest.confirm : false
                text: qsTr("取消")
                onClicked: modal.resolve(false)
            }
            UiButton {
                id: acceptButton
                primary: true
                text: qsTr("确定")
                enabled: !modal.choosingColor || (modal.activePicker && modal.activePicker.acceptable)
                onClicked: modal.resolve(true)
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 1
        border.color: Theme.inputBorder
    }
}
