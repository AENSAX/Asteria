pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Asteria

UiScrollView {
    id: editor
    required property LibraryController library
    readonly property bool editing: library.fileEditing
    function handleRatingTab(event): bool {
        event.accepted = false
        if ((event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backtab)
            || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) return false
        event.accepted = true
        if (!event.isAutoRepeat)
            library.cycleEditRating(event.key === Qt.Key_Backtab || (event.modifiers & Qt.ShiftModifier) ? -1 : 1)
        return true
    }
    clip: true
    contentWidth: availableWidth
    contentHeight: formLoader.active ? formLoader.height : 0

    Loader {
        id: formLoader
        width: editor.availableWidth
        height: Math.max(editor.availableHeight, Theme.controlHeight * 5 + 32)
        active: editor.editing && editor.visible
        sourceComponent: ColumnLayout {
            spacing: 8
            Timer {
                interval: 0
                running: true
                onTriggered: if (editor.visible && editor.editing) tags.forceActiveFocus()
            }
            UiSectionTitle {
                objectName: "editScopeHeading"
                Layout.fillWidth: true
                text: editor.library.batchEditing ? qsTr("编辑 %1 个文件").arg(editor.library.editTargetCount) : qsTr("编辑")
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 0
                spacing: 16

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    spacing: 6
                    UiSectionTitle {
                        text: qsTr("标签")
                    }
                    UiScrollView {
                        id: tagScroll
                        objectName: "editTagsViewport"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        clip: true
                        contentWidth: availableWidth
                        background: UiInputSurface { }
                        UiTextArea {
                            id: tags
                            TagCompletion { id: completion; library: editor.library; field: tags; commaSeparated: true }
                            Keys.priority: Keys.BeforeItem
                            Keys.onPressed: event => {
                                if (!editor.handleRatingTab(event)) completion.handleKey(event)
                            }
                            Keys.onShortcutOverride: event => completion.overrideShortcut(event)
                            objectName: "editTags"
                            text: editor.library.editTagsText
                            onTextChanged: editor.library.editTagsText = text
                            readOnly: editor.library.savingEdits
                            placeholderText: qsTr("namespace:值, 描述标签")
                            Accessible.name: qsTr("标签，逗号分隔")
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    spacing: 6
                    UiSectionTitle {
                        text: qsTr("来源")
                    }
                    UiScrollView {
                        objectName: "editSourcesViewport"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        clip: true
                        contentWidth: availableWidth
                        background: UiInputSurface { }
                        UiTextArea {
                            id: sources
                            Keys.priority: Keys.BeforeItem
                            Keys.onPressed: event => editor.handleRatingTab(event)
                            objectName: "editSources"
                            text: editor.library.editSourcesText
                            onTextChanged: editor.library.editSourcesText = text
                            readOnly: editor.library.savingEdits
                            placeholderText: qsTr("每行一个网址或其他来源")
                            Accessible.name: qsTr("来源，每行一条")
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                Layout.maximumHeight: Theme.controlHeight
                spacing: 8
                UiSectionTitle { text: qsTr("分级") }
                Repeater {
                    model: editor.library.contentRatings
                    delegate: UiButton {
                        required property var modelData
                        objectName: "edit-rating-" + modelData.value
                        text: modelData.label
                        primary: editor.library.editRating === modelData.value
                        enabled: !editor.library.savingEdits
                        onClicked: editor.library.editRating = modelData.value
                    }
                }
                Item { Layout.fillWidth: true }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                Layout.maximumHeight: Theme.controlHeight
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "cancelPostEdit"
                    text: qsTr("取消")
                    enabled: !editor.library.savingEdits
                    onClicked: editor.library.cancelEdit()
                }
                UiButton {
                    objectName: "savePostEdit"
                    primary: true
                    text: editor.library.savingEdits ? qsTr("保存中") : qsTr("保存")
                    enabled: !editor.library.savingEdits
                    onClicked: editor.library.saveEdit()
                }
            }
        }
    }
}
