pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria
Popup {
    id: menu
    objectName: "postContextMenu"
    required property LibraryController library
    readonly property bool canAct: library.ready && library.gridSelectedCount > 0 && !library.busy && !library.importing && !library.editing
    padding: 8
    margins: 8
    width: Math.max(96, Math.max(copyAction.implicitWidth, exportAction.implicitWidth, editAction.implicitWidth, action.implicitWidth, generationAction.visible ? generationAction.implicitWidth : 0, ratingAction.visible ? ratingAction.implicitWidth : 0, menu.library.canRestoreSelection ? restoreAction.implicitWidth : 0) + leftPadding + rightPadding)
    height: actions.implicitHeight + topPadding + bottomPadding
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.surfaceBackground }
    onClosed: generationMenu.close()
    Timer {
        id: submenuDelay
        interval: 160
        onTriggered: if (!generationAction.hovered && !submenuHover.hovered) generationMenu.close()
    }
    contentItem: Column {
        id: actions
        UiButton {
            id: editAction
            objectName: "editSelectionAction"
            width: parent.width
            text: qsTr("编辑")
            horizontalAlignment: Text.AlignLeft
            enabled: menu.canAct
            onClicked: { menu.close(); menu.library.beginSelectionEdit() }
        }
        UiButton {
            id: copyAction
            objectName: "copyImageAction"
            width: parent.width
            text: qsTr("复制图片")
            horizontalAlignment: Text.AlignLeft
            enabled: menu.canAct && menu.library.gridSelectedCount === 1 && !menu.library.loadingPost
                     && String(menu.library.selectedPost.mimeType || "").startsWith("image/")
            onClicked: { menu.close(); menu.library.copyImage() }
        }
        UiButton {
            id: generationAction
            objectName: "generateTagsAction"
            width: parent.width
            text: qsTr("生成标签")
            horizontalAlignment: Text.AlignLeft
            visible: menu.library.ai.enabled && !menu.library.loadingPost && String(menu.library.selectedPost.mimeType || "").startsWith("image/")
            enabled: menu.canAct && !menu.library.ai.saving
            onHoveredChanged: {
                if (hovered && enabled) { submenuDelay.stop(); generationMenu.open() }
                else submenuDelay.restart()
            }
            onClicked: generationMenu.open()
            Keys.onRightPressed: { generationMenu.open(); appendTags.forceActiveFocus() }
            Popup {
                id: generationMenu
                objectName: "generateTagsSubmenu"
                x: generationAction.width + menu.rightPadding
                y: -menu.topPadding
                margins: 8; padding: 8
                width: Math.max(appendTags.implicitWidth, overwriteTags.implicitWidth) + leftPadding + rightPadding
                height: generationChoices.implicitHeight + topPadding + bottomPadding
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                background: Rectangle { color: Theme.surfaceBackground }
                contentItem: Column {
                    id: generationChoices
                    HoverHandler {
                        id: submenuHover
                        onHoveredChanged: hovered ? submenuDelay.stop() : submenuDelay.restart()
                    }
                    UiButton {
                        id: appendTags
                        objectName: "appendGeneratedTags"
                        text: qsTr("追加")
                        width: parent.width; horizontalAlignment: Text.AlignLeft
                        enabled: menu.canAct
                        onClicked: { menu.close(); menu.library.generateTags(false) }
                    }
                    UiButton {
                        id: overwriteTags
                        objectName: "overwriteGeneratedTags"
                        text: qsTr("覆盖")
                        width: parent.width; horizontalAlignment: Text.AlignLeft
                        enabled: menu.canAct
                        onClicked: { menu.close(); menu.library.generateTags(true) }
                    }
                }
            }
        }
        UiButton {
            id: ratingAction
            objectName: "generateRatingAction"
            width: parent.width
            text: qsTr("生成分级")
            horizontalAlignment: Text.AlignLeft
            visible: generationAction.visible
            enabled: menu.canAct && !menu.library.ai.saving
            onClicked: { menu.close(); menu.library.generateRating() }
        }
        UiButton {
            id: exportAction
            objectName: "exportSelectionAction"
            width: parent.width
            text: qsTr("导出文件")
            horizontalAlignment: Text.AlignLeft
            opensExternal: true
            enabled: menu.canAct
            onClicked: { menu.close(); menu.library.requestExportSelection() }
        }
        UiButton {
            id: restoreAction
            objectName: "restoreSelectionAction"
            width: parent.width
            visible: menu.library.canRestoreSelection
            enabled: menu.canAct
            text: qsTr("从回收站还原")
            horizontalAlignment: Text.AlignLeft
            onClicked: { menu.close(); menu.library.restoreSelection() }
        }
        UiButton {
            id: action
            objectName: "deleteSelectionAction"
            width: parent.width
            text: qsTr("删除")
            horizontalAlignment: Text.AlignLeft
            enabled: menu.canAct
            onClicked: { menu.close(); menu.library.requestDeleteSelection() }
        }
    }
}
