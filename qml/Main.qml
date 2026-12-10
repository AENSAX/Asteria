pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Dialogs as NativeDialogs
import Asteria

Window {
    id: window

    required property LibraryController library
    required property AppearanceSettings appearance
    property string currentSection: qsTr("帖子")
    readonly property bool maximized: visibility === Window.Maximized
    onCurrentSectionChanged: if (library && currentSection !== qsTr("帖子")) library.setOrdering(false)
    property string settingsSection: "appearance"
    property bool exitPromptPending: false
    readonly property bool activeEditor: library.fileEditing
        ? currentSection === qsTr("帖子") && library.detailView
        : library.artists.editing ? currentSection === qsTr("画师")
        : library.tags.editing && currentSection === qsTr("标签")
    readonly property bool editShortcutsEnabled: activeEditor && !library.savingEdits
        && !feedback.modal.visible && !secondaryMenuBar.popupOpen

    Shortcut {
        sequence: "Escape"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: window.editShortcutsEnabled
        onActivated: window.library.cancelEdit()
    }
    Shortcut {
        sequence: "Ctrl+S"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: window.editShortcutsEnabled
        onActivated: {
            windowActions.commitInputMethod()
            if (window.library.fileEditing) window.library.saveEdit()
            else if (window.library.artists.editing && window.library.artists.dirty) window.library.artists.save()
            else if (window.library.tags.editing && window.library.tags.dirty) window.library.tags.save()
        }
    }
    Shortcut {
        sequence: "Tab"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: window.editShortcutsEnabled && window.library.fileEditing
        onActivated: window.library.cycleEditRating(1)
    }
    Shortcut {
        sequence: "Shift+Tab"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: window.editShortcutsEnabled && window.library.fileEditing
        onActivated: window.library.cycleEditRating(-1)
    }

    width: 1280
    height: 800
    minimumWidth: 640
    minimumHeight: 480
    visible: library.windowState.ready && appearance.ready && library.ai.ready
    title: Qt.application.name
    color: Theme.windowBackground
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinMaxButtonsHint

    Binding {
        target: Theme
        property: "overrides"
        value: window.appearance.colors
    }
    Binding {
        target: Theme
        property: "configuredFontFamily"
        value: window.appearance.fontFamily
    }
    Binding {
        target: Theme
        property: "configuredFontPixelSize"
        value: window.appearance.fontPixelSize
    }
    Binding {
        target: window.library
        property: "gridPageSize"
        value: window.appearance.gridPageSize
    }
    Binding {
        target: Theme
        property: "configuredThumbnailSize"
        value: window.appearance.thumbnailSize
    }
    Component.onCompleted: {
        library.windowState.attach(window)
        if (appearance.errorDetails.length > 0)
            feedback.showMessage(qsTr("外观设置"), appearance.errorDetails, "")
    }

    onClosing: close => {
        close.accepted = false
        if (!tray.hideWindow(window)) window.showMinimized()
    }

    function finishExit(): void {
        feedback.shutdown()
        Qt.quit()
    }

    function requestExit(): void {
        if (exitPromptPending) return
        const running = library.busy || library.importing || library.imports.working || library.savingEdits || library.filtersSaving || appearance.saving || library.ai.saving
                        || (!library.ready && library.errorDetails.length === 0)
        if (!running && !library.editDirty) { finishExit(); return }
        tray.restoreWindow(window)
        exitPromptPending = true
        let message = running
            ? qsTr("仍有任务进行中，确定退出吗？\n后续处理将停止，并等待当前操作安全结束；已完成的数据会保留。")
            : qsTr("编辑内容尚未保存，确定放弃并退出吗？")
        if (running && library.editDirty) message += "\n" + qsTr("尚未保存的编辑内容将放弃。")
        feedback.confirm(qsTr("退出 Asteria"), message,
            function() { window.finishExit() },
            function() { window.exitPromptPending = false })
    }

    TrayController {
        id: tray
        objectName: "systemTray"
        onRestoreRequested: tray.restoreWindow(window)
        onQuitRequested: window.requestExit()
    }

    UiFeedback {
        id: feedback
        ownerWindow: window
        editReminderVisible: (window.library.tags.editing && window.currentSection !== qsTr("标签"))
                             || (window.library.artists.editing && window.currentSection !== qsTr("画师"))
                             || (window.library.fileEditing
                                 && (window.currentSection !== qsTr("帖子") || !window.library.detailView))
        editReminderTitle: window.library.tags.editing ? qsTr("标签编辑中")
                           : window.library.artists.editing ? qsTr("画师编辑中")
                           : window.library.batchEditing ? qsTr("批量编辑中 · %1 个文件").arg(window.library.editTargetCount)
                           : qsTr("文件编辑中")
        onEditResumeRequested: {
            if (window.library.fileEditing) {
                window.library.showDetails()
                window.currentSection = qsTr("帖子")
            } else if (window.library.tags.editing) {
                window.currentSection = qsTr("标签")
            } else if (window.library.artists.editing) {
                window.currentSection = qsTr("画师")
            }
        }
        taskActionsEnabled: window.library.ready && !window.library.editing && !window.library.busy
                            && !modal.visible
        onTaskActionRequested: (taskId, action) => {
            if (action === "cancel-import") window.library.cancelImport()
            else if (action === "cancel-transfer") window.library.cancelTransfer()
            else if (action === "cancel-export") window.library.cancelExport()
            else if (action === "cancel-ai") window.library.ai.cancel()
            else window.library.importAction(taskId, action)
        }
    }

    WindowActions {
        id: windowActions
    }

    TitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        targetWindow: window
        dragThreshold: windowActions.dragThreshold
        activeSection: window.currentSection
        onSectionSelected: section => window.currentSection = section
        onMoveRequested: windowActions.startMove(window)
    }

    SecondaryMenuBar {
        id: secondaryMenuBar
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: titleBar.bottom
        library: window.library
        currentSection: window.currentSection
        settingsSection: window.settingsSection
        onFilesRequested: imageDialog.open()
        onFolderRequested: importFolderDialog.open()
        onSettingsSelected: section => window.settingsSection = section
    }

    PostsPage {
        id: postsPage
        library: window.library
        backNavigationEnabled: !feedback.modal.visible && !secondaryMenuBar.popupOpen
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom
        anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("帖子")
        onMediaError: message => feedback.notify(qsTr("查看文件"), message, "error")

    }

    ImportPage {
        library: window.library
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom; anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("导入")
        shortcutsEnabled: !feedback.modal.visible
    }
    Connections {
        target: window.library.imports
        function onOpened() { window.currentSection = qsTr("导入") }
        function onWarning(message) { feedback.notify(qsTr("导入"), message, "warning") }
        function onErrorRequested(message) { feedback.showMessage(qsTr("导入文件"), message, "") }
    }

    ArtistsPage {
        library: window.library
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom
        anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("画师")
    }
    Connections {
        target: window.library.artists
        function onErrorOccurred(message) { feedback.showMessage(qsTr("画师资料"), message, "") }
        function onSaved() { feedback.notify(qsTr("已保存"), qsTr("画师资料已保存"), "success") }
        function onDeleted() { feedback.notify(qsTr("画师"), qsTr("已删除画师记录"), "success") }
        function onDeletionConfirmationRequested(name) {
            feedback.confirm(qsTr("删除画师"), qsTr("删除画师“%1”？文件及其标签将保留。").arg(name),
                function() { window.library.artists.confirmDeletion() }, function() { window.library.artists.rejectDeletion() })
        }
    }

    TagsPage {
        library: window.library
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom
        anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("标签")
    }
    Connections {
        target: window.library.tags
        function onErrorOccurred(message) { feedback.showMessage(qsTr("标签"), message, "") }
        function onMutated(id, name, deleted) { feedback.notify(qsTr("标签"), deleted ? qsTr("已删除标签") : qsTr("已重命名标签"), "success") }
        function onDeletionConfirmationRequested(message) {
            feedback.confirm(qsTr("删除标签"), message,
                function() { window.library.tags.confirmDeletion() }, function() { window.library.tags.rejectDeletion() })
        }
    }

    SettingsPage {
        objectName: "settingsPage"
        library: window.library
        appearance: window.appearance
        previewPost: window.library.selectedPost
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom
        anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("设置") && window.settingsSection === "appearance"
        onColorRequested: (key, label, currentColor) => feedback.pickColor(label, currentColor,
            function(value) { window.appearance.setColor(key, value) },
            function(value) { window.appearance.previewColor(key, value) },
            function() { window.appearance.clearPreview() })
    }
    AiSettingsPage {
        objectName: "aiSettingsPage"
        library: window.library
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom; anchors.bottom: parent.bottom
        visible: window.currentSection === qsTr("设置") && window.settingsSection === "ai"
    }
    Connections {
        target: window.library.ai
        function onErrorOccurred(message) { feedback.notify(qsTr("人工智能"), message, "warning") }
        function onConfirmationRequested(images, skipped, rating) {
            let message = rating ? qsTr("为%1张图片生成分级并替换现有分级？\n标签和来源保持不变。").arg(images)
                                 : qsTr("覆盖%1张图片的全部现有标签？\n来源和分级保持不变。").arg(images)
            if (skipped > 0) message += qsTr("\n跳过%1个非图片文件。").arg(skipped)
            feedback.confirm(rating ? qsTr("生成分级") : qsTr("覆盖标签"), message,
                function() { window.library.ai.confirmGeneration() }, function() { window.library.ai.rejectGeneration() })
        }
        function onTaskStarted(title) {
            feedback.notifications.beginTask("ai-tagging", title, 0, [{id:"cancel-ai",label:qsTr("取消")}])
        }
        function onTaskProgress(stage, done, total) {
            feedback.notifications.updateTask("ai-tagging", done, total)
            feedback.notifications.updateTaskMessage("ai-tagging", stage)
        }
        function onTaskFinished(message, severity, details) {
            feedback.notifications.finishTask("ai-tagging", message, severity, details)
        }
    }
    Loader {
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: secondaryMenuBar.bottom; anchors.bottom: parent.bottom
        active: window.currentSection === qsTr("设置") && window.settingsSection === "storage"
        sourceComponent: Component {
            StorageSettingsPage {
                library: window.library
                onDirectoryRequested: originals => { storageDialog.originals = originals; storageDialog.open() }
            }
        }
    }
    NativeDialogs.FolderDialog {
        id: exportDialog
        title: qsTr("导出文件")
        onAccepted: window.library.startExport(selectedFolder)
        onRejected: window.library.cancelExportDialog()
    }
    NativeDialogs.FolderDialog {
        id: storageDialog
        property bool originals: true
        title: originals ? qsTr("选择原图目录") : qsTr("选择缩略图目录")
        onAccepted: {
            const target = selectedFolder
            const isOriginal = originals
            feedback.confirm(qsTr("迁移文件"), qsTr("将%1迁移到所选空目录？").arg(isOriginal ? qsTr("原图") : qsTr("缩略图")),
                function() { window.library.migrateStorage(isOriginal, target) }, function() {})
        }
    }
    Connections {
        target: window.appearance
        function onErrorOccurred() {
            feedback.showMessage(qsTr("外观设置"), window.appearance.errorDetails, "")
        }
    }

    NativeDialogs.FileDialog {
        id: imageDialog
        title: qsTr("导入图片")
        fileMode: NativeDialogs.FileDialog.OpenFiles
        nameFilters: [qsTr("图片 (*.png *.jpg *.jpeg *.webp *.gif *.bmp *.tif *.tiff)")]
        onAccepted: window.library.importImages(selectedFiles)
    }
    NativeDialogs.FolderDialog {
        id: importFolderDialog
        title: qsTr("添加文件夹")
        onAccepted: window.library.imports.add([selectedFolder])
    }

    Connections {
        target: window.library
        function onMcpEditFinished(success, message) {
            feedback.notify(qsTr("AI 编辑"), message, success ? "success" : "warning")
        }
        function onErrorOccurred() {
            feedback.showMessage(qsTr("操作失败"), qsTr("操作未能完成。"), window.library.errorDetails)
        }
        function onStorageStarted() {
            feedback.notifications.beginTask("storage-migration", qsTr("迁移文件"), 0)
        }
        function onStorageAdvanced(processed, total) {
            feedback.notifications.updateTask("storage-migration", processed, total)
        }
        function onStorageCompleted(warning, error) {
            feedback.notifications.finishTask("storage-migration", error || warning || qsTr("迁移完成"),
                error ? "error" : warning ? "warning" : "success", "")
        }
        function onMutationCompleted(warning) {
            if (warning) feedback.notify(qsTr("文件操作"), warning, "warning")
        }
        function onDeletionConfirmationRequested(count, permanentCount) {
            const message = count === permanentCount
                ? qsTr("永久删除选中的 %1 个文件及其标签、来源和缩略图？此操作无法撤销。").arg(count)
                : qsTr("选中的 %1 个文件中，%2 个将永久删除，其余移入回收站。永久删除无法撤销。").arg(count).arg(permanentCount)
            feedback.confirm(qsTr("删除文件"), message,
                function() { window.library.confirmDeletion() }, function() { window.library.cancelDeletion() })
        }
        function onDeletionStarted(total) { feedback.notifications.beginTask("file-deletion", qsTr("删除文件"), total) }
        function onDeletionAdvanced(done, total) { feedback.notifications.updateTask("file-deletion", done, total) }
        function onDeletionCompleted(deleted, failed, message) {
            feedback.notifications.finishTask("file-deletion", qsTr("已处理 %1 · 失败 %2").arg(deleted).arg(failed),
                failed > 0 || message ? "warning" : "success", message)
        }
        function onBatchEditConfirmationRequested(message) {
            feedback.confirm(qsTr("批量编辑"), message,
                function() { window.library.confirmBatchEdit() }, function() { window.library.rejectBatchEdit() })
        }
        function onMetadataSaved() {
            feedback.notify(qsTr("已保存"), qsTr("文件信息已更新。"), "success")
        }
        function onCollectionOpened() { window.currentSection = qsTr("帖子") }
        function onTransferStarted(title) { feedback.notifications.beginTask("media-transfer", title, 0, [{id: "cancel-transfer", label: qsTr("取消")}]) }
        function onTransferAdvanced(done, total) { feedback.notifications.updateTask("media-transfer", done, total) }
        function onTransferCompleted(message, severity, details) { feedback.notifications.finishTask("media-transfer", message, severity, details) }
        function onExportDirectoryRequested() { exportDialog.open() }
        function onExportStarted() {
            feedback.notifications.beginTask("file-export", qsTr("导出文件"), 0, [{id: "cancel-export", label: qsTr("取消")}])
        }
        function onExportAdvanced(done, total) { feedback.notifications.updateTask("file-export", done, total) }
        function onExportCompleted(copied, failed, cancelled, details) {
            const message = qsTr("已导出 %1 · 失败 %2").arg(copied).arg(failed) + (cancelled ? qsTr(" · 已取消") : "")
            feedback.notifications.finishTask("file-export", message, failed > 0 || cancelled || details.length > 0 ? "warning" : "success", details)
        }
        function onImportStarted(total, taskId) {
            feedback.notifications.beginTask(taskId, qsTr("导入图片"), total, [{id: "cancel-import", label: qsTr("取消")}])
        }
        function onImportAdvanced(processed, total, taskId) { feedback.notifications.updateTask(taskId, processed, total) }
        function onImportCompleted(imported, duplicates, failed, details, taskId) {
            const message = qsTr("已导入 %1 · 重复 %2 · 失败 %3").arg(imported).arg(duplicates).arg(failed)
            const actions = []
            if (imported > 0) actions.push({id: "new", label: qsTr("查看新导入")})
            if (duplicates > 0) actions.push({id: "duplicates", label: qsTr("查看重复项")})
            if (failed > 0) actions.push({id: "retry", label: qsTr("重试失败项")})
            feedback.notifications.finishTask(taskId, message, failed > 0 || details.length > 0 ? "warning" : "success", details, actions)
        }
    }

    DropArea {
        id: imageDropArea
        objectName: "imageImportDropArea"
        anchors.fill: parent
        z: 200
        enabled: window.library.ready && !window.library.importing && !window.library.busy
                 && !window.library.editing && !window.library.ordering && !feedback.modal.visible
        onEntered: drag => {
            drag.accepted = !!(drag.supportedActions & Qt.CopyAction) && window.library.acceptsImageDrop(drag.urls, drag.html)
            if (drag.accepted) drag.accept(Qt.CopyAction)
        }
        onDropped: drop => {
            if (!imageDropArea.enabled || !(drop.supportedActions & Qt.CopyAction)
                || !window.library.acceptsImageDrop(drop.urls, drop.html)) {
                drop.accepted = false
                return
            }
            drop.accept(Qt.CopyAction)
            window.library.importDroppedImages(drop.urls, drop.html,
                drop.getDataAsString('application/x-qt-windows-mime;value="HTML Format"'))
        }
    }

    WindowResizeArea {
        anchors.fill: parent
        enabled: !window.maximized && window.visibility !== Window.FullScreen
        onResizeRequested: edges => windowActions.startResize(window, edges)
    }
}
