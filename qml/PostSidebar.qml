pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

UiScrollView {
    id: sidebar
    required property LibraryController library
    required property var post
    property bool editEnabled: !!post.postId
    property bool editing: false
    readonly property bool informationFocused: informationFocus.activeFocus
    readonly property bool showingOverview: library.selectedPostId === 0
    component InformationText: UiTextArea {
        readOnly: true
        selectByKeyboard: true
        padding: 0
        leftPadding: 0
        rightPadding: 0
        topPadding: Theme.informationTextPadding
        bottomPadding: Theme.informationTextPadding
        implicitHeight: Math.ceil(contentHeight) + topPadding + bottomPadding
        wrapMode: TextEdit.WrapAnywhere
    }
    signal editRequested()
    signal restoreRequested()
    readonly property var groups: post.tagGroups || [{ "namespace": "", "values": [] }]
    readonly property var informationRows: {
        if (!post.postId) return []
        return [
            { label: qsTr("编号"), value: String(post.postId) },
            { label: qsTr("导入任务"), value: post.importTaskId || "" },
            { label: qsTr("格式"), value: String(post.extension || post.mimeType || "").toUpperCase() },
            { label: qsTr("分级"), value: post.ratingLabel || "", isRating: true },
            { label: qsTr("尺寸"), value: post.imageWidth + " × " + post.imageHeight },
            { label: qsTr("大小"), value: formatBytes(post.sizeBytes || 0) },
            { label: qsTr("导入"), value: post.importedAt ? Qt.formatDateTime(new Date(post.importedAt), "yyyy-MM-dd hh:mm:ss") : "" }
        ]
    }
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    onPostChanged: viewport.contentY = 0
    Binding {
        target: sidebar.library
        property: "sidebarTagLimit"
        value: sidebar.visible && sidebar.showingOverview ? overview.capacity : 0
    }

    function formatBytes(bytes: real): string {
        const units = ["B", "KiB", "MiB", "GiB", "TiB"]
        let value = Math.max(0, bytes)
        let unit = 0
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024
            ++unit
        }
        return (unit === 0 ? String(value) : value.toFixed(2)) + " " + units[unit]
    }

    contentItem: Flickable {
        id: viewport
        objectName: "postSidebarViewport"
        contentWidth: width
        contentHeight: sidebar.showingOverview ? height : content.implicitHeight
        interactive: !sidebar.showingOverview
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        TagOverview {
            id: overview
            objectName: "tagOverview"
            library: sidebar.library
            width: viewport.width
            height: viewport.height
            visible: sidebar.showingOverview
        }

        Column {
            id: content
            visible: !sidebar.showingOverview
            width: Math.max(0, viewport.width - 10)
            spacing: 24

            Repeater {
                model: sidebar.groups
                delegate: Column {
                    id: group
                    required property var modelData
                    objectName: "namespace-group-" + modelData.namespace
                    width: content.width
                    spacing: Theme.sidebarHeadingSpacing

                    UiSectionTitle {
                        objectName: "namespace-heading-" + group.modelData.namespace
                        width: group.width
                        text: group.modelData.namespace || qsTr("描述")
                        wrapMode: Text.WrapAnywhere
                    }
                    Column {
                        width: group.width
                        spacing: Theme.sidebarRowSpacing
                        Repeater {
                            model: group.modelData.values
                            delegate: TagLink {
                                required property string modelData
                                library: sidebar.library
                                tag: (group.modelData.namespace ? group.modelData.namespace + ":" : "") + modelData
                                objectName: "tag-value-" + modelData
                                width: group.width
                                text: modelData
                            }
                        }
                    }
                }
            }

            Column {
                objectName: "postOperations"
                width: parent.width
                spacing: Theme.sidebarHeadingSpacing
                UiSectionTitle {
                    text: qsTr("操作")
                }
                UiButton {
                    compact: true
                    objectName: "editPostButton"
                    implicitWidth: implicitContentWidth + 16
                    rightPadding: 16
                    visible: !!sidebar.post.postId
                    enabled: sidebar.editEnabled && !sidebar.editing
                    text: qsTr("编辑")
                    onClicked: sidebar.editRequested()
                }
                UiButton {
                    compact: true
                    text: qsTr("还原")
                    visible: !!sidebar.post.trashed
                    enabled: sidebar.editEnabled && !sidebar.editing
                    onClicked: sidebar.restoreRequested()
                }
            }
            FocusScope {
                id: informationFocus
                width: parent.width
                implicitHeight: informationContent.implicitHeight
                Column {
                    id: informationContent
                    width: parent.width
                    spacing: Theme.sidebarHeadingSpacing
                    UiSectionTitle {
                        text: qsTr("信息")
                    }
                    Row {
                        id: sourcesRow
                        objectName: "postSourcesRow"
                        width: parent.width
                        visible: !!sidebar.post.postId
                        spacing: 8
                        InformationText {
                            id: sourceLabel
                            text: qsTr("来源")
                            color: Theme.mutedText
                        }
                        Column {
                            id: sourceValues
                            width: Math.max(0, sourcesRow.width - sourceLabel.width - sourcesRow.spacing)
                            spacing: Theme.sidebarRowSpacing
                            Repeater {
                                model: sidebar.post.sources || []
                                delegate: InformationText {
                                    required property string modelData
                                    objectName: "post-source-" + modelData
                                    width: sourceValues.width
                                    text: modelData
                                    color: Theme.text
                                    wrapMode: TextEdit.WrapAnywhere
                                }
                            }
                            InformationText {
                                objectName: "emptyPostSources"
                                visible: (sidebar.post.sources || []).length === 0
                                text: "—"
                                color: Theme.mutedText
                            }
                        }
                    }
                    Column {
                        objectName: "postInformation"
                        visible: !!sidebar.post.postId
                        width: parent.width
                        spacing: Theme.sidebarRowSpacing
                        Repeater {
                            model: sidebar.informationRows
                            delegate: RowLayout {
                                id: row
                                required property var modelData
                                width: content.width
                                spacing: 8
                                InformationText {
                                    Layout.alignment: Qt.AlignTop
                                    text: row.modelData.label
                                    color: Theme.mutedText
                                }
                                InformationText {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignTop
                                    objectName: "information-value-" + row.modelData.label
                                    text: row.modelData.value
                                    color: row.modelData.isRating === true ? Theme.ratingColor(sidebar.post.rating) : Theme.text
                                }
                            }
                        }
                    }
                }
            }

        }
    }
}
