pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiScrollView {
    id: editor
    required property TagController tags
    clip: true
    contentWidth: availableWidth
    Loader {
        width: Math.min(editor.availableWidth, Theme.artistContentWidth)
        active: editor.tags.editing
        sourceComponent: Column {
            spacing: Theme.artistSectionSpacing
            Flow {
                width: parent.width
                spacing: Theme.artistStyleSpacing
                UiSectionTitle { text: qsTr("重命名标签") }
                UiButton { objectName: "saveTagRename"; compact: true; implicitWidth: implicitContentWidth; primary: true; text: editor.tags.saving ? qsTr("保存中") : qsTr("保存"); enabled: editor.tags.dirty && !editor.tags.saving; onClicked: editor.tags.save() }
                UiButton { objectName: "cancelTagRename"; compact: true; implicitWidth: implicitContentWidth; text: qsTr("取消"); enabled: !editor.tags.saving; onClicked: editor.tags.cancelEdit() }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("namespace") }
                UiTextField { objectName: "tagRenameNamespace"; width: parent.width; maximumLength: 4096; text: editor.tags.draftNamespace; readOnly: editor.tags.saving; onTextEdited: editor.tags.draftNamespace = text }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("名称") }
                UiTextField { objectName: "tagRenameName"; width: parent.width; maximumLength: 4096; text: editor.tags.draftName; readOnly: editor.tags.saving; onTextEdited: editor.tags.draftName = text }
            }
            UiText {
                width: parent.width
                text: qsTr("文件 %1 · 回收站 %2 · 画师 %3").arg(editor.tags.selected.fileCount || 0).arg(editor.tags.selected.trashCount || 0).arg(editor.tags.selected.artistCount || 0)
                color: Theme.mutedText
                wrapMode: Text.Wrap
            }
        }
    }
}
