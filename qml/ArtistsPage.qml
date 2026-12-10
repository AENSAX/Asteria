pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Item {
    id: page
    objectName: "artistsPage"
    required property LibraryController library
    readonly property ArtistController artists: library.artists
    onVisibleChanged: artists.setActive(visible)
    Component.onCompleted: artists.setActive(visible)

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.pageMargin
        anchors.topMargin: Theme.pageTopMargin
        spacing: Theme.pageColumnSpacing

        ColumnLayout {
            Layout.preferredWidth: Theme.pageSidebarWidth
            Layout.minimumWidth: Theme.pageSidebarWidth
            Layout.maximumWidth: Theme.pageSidebarWidth
            Layout.fillHeight: true
            spacing: Theme.pageColumnSpacing
            UiTextField {
                id: searchField
                objectName: "artistSearch"
                Layout.fillWidth: true
                placeholderText: qsTr("查找画师")
                Accessible.name: placeholderText
                text: page.artists.searchText
                readOnly: page.artists.editing
                onTextEdited: searchDelay.restart()
                onAccepted: { searchDelay.stop(); page.artists.search(text) }
                Timer { id: searchDelay; interval: 150; onTriggered: page.artists.search(searchField.text) }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Theme.artistFieldSpacing
                RowLayout {
                    Layout.fillWidth: true
                    UiSectionTitle { text: qsTr("画师") }
                    UiText { objectName: "artistCount"; text: page.artists.count; color: Theme.mutedText }
                    Item { Layout.fillWidth: true }
                    BusyIndicator { running: page.artists.loadingDirectory; visible: running; implicitWidth: 20; implicitHeight: 20 }
                }
                ListView {
                    id: list
                    readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: list }
                    objectName: "artistList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: page.artists.model
                    enabled: !page.artists.editing
                    keyNavigationEnabled: false
                    boundsBehavior: Flickable.StopAtBounds
                    Keys.onUpPressed: page.artists.move(-1)
                    Keys.onDownPressed: page.artists.move(1)
                    delegate: UiButton {
                        id: artistRow
                        required property var artistId
                        required property var artistName
                        required property var fileCount
                        required property int index
                        objectName: "artist-row-" + (artistId || 0)
                        width: list.width
                        text: artistName || ""
                        primary: artistId === page.artists.selectedId && !page.artists.creating
                        focusPolicy: Qt.NoFocus
                        horizontalAlignment: Text.AlignLeft
                        onClicked: { list.forceActiveFocus(); page.artists.selectRow(index) }
                        contentItem: Row {
                            spacing: 8
                            UiText {
                                id: rowName
                                width: Math.max(0, artistRow.width - rowCount.implicitWidth - parent.spacing)
                                text: artistRow.text
                                font: artistRow.font
                                color: artistRow.primary ? Theme.selectedText : artistRow.hovered ? Theme.linkHover : Theme.link
                                elide: Text.ElideRight
                            }
                            UiText { id: rowCount; text: artistRow.fileCount === undefined ? "" : artistRow.fileCount; color: Theme.mutedText }
                        }
                        ToolTip {
                            visible: artistRow.hovered && rowName.truncated
                            delay: 500
                            width: Math.min(Theme.artistContentWidth, Math.max(0, page.width - Theme.pageMargin * 2), implicitWidth)
                            text: artistRow.text
                            contentItem: UiText { text: artistRow.text; wrapMode: Text.WrapAnywhere }
                            background: Rectangle { color: Theme.surfaceBackground }
                        }
                    }
                    ScrollBar.vertical: ScrollBar { }
                    Connections {
                        target: page.artists
                        function onSelectionChanged() {
                            if (page.artists.selectedRow >= 0)
                                list.positionViewAtIndex(page.artists.selectedRow, ListView.Contain)
                        }
                        function onEditChanged() {
                            if (page.artists.editing) { searchDelay.stop(); searchField.text = page.artists.searchText }
                        }
                    }
                }
            }
        }

        Item {
            id: right
            Layout.fillWidth: true
            Layout.fillHeight: true
            Column {
                width: Math.min(parent.width, Theme.artistContentWidth)
                spacing: Theme.artistFieldSpacing
                visible: page.artists.selectedId === 0 && !page.artists.creating && !page.artists.loadingDirectory && !page.artists.failed
                UiSectionTitle { text: page.artists.searchText.trim().length ? qsTr("没有匹配的画师") : qsTr("尚无画师") }
                UiText {
                    visible: page.artists.searchText.trim().length === 0
                    width: parent.width
                    text: qsTr("点击“创建”添加画师。")
                    color: Theme.mutedText
                    wrapMode: Text.Wrap
                }
            }
            ColumnLayout {
                anchors.fill: parent
                visible: page.artists.selectedId > 0 || page.artists.creating
                spacing: Theme.artistSectionSpacing
                Item {
                    id: heading
                    Layout.preferredWidth: Math.min(right.width, Theme.artistContentWidth)
                    Layout.preferredHeight: titleContent.implicitHeight
                    Flow {
                        id: titleContent
                        width: heading.width
                        spacing: Theme.artistStyleSpacing
                        UiSectionTitle {
                            id: artistTitle
                            objectName: "artistName"
                            text: page.artists.creating ? qsTr("创建画师") : page.artists.name
                            width: Math.min(implicitWidth, titleContent.width)
                            elide: Text.ElideRight
                            HoverHandler { id: titleHover }
                            ToolTip {
                                visible: titleHover.hovered && artistTitle.truncated
                                delay: 500
                                width: Math.min(Theme.artistContentWidth, Math.max(0, page.width - Theme.pageMargin * 2), implicitWidth)
                                contentItem: UiText { text: artistTitle.text; wrapMode: Text.WrapAnywhere }
                                background: Rectangle { color: Theme.surfaceBackground }
                            }
                        }
                        UiButton {
                            objectName: "artistFileCount"
                            visible: !page.artists.creating
                            text: page.artists.fileCount
                            compact: true
                            implicitWidth: implicitContentWidth
                            width: Math.min(implicitWidth, titleContent.width)
                            enabled: page.artists.canEdit && page.artists.fileCount > 0
                            onClicked: page.artists.viewAllCollection()
                        }
                        UiButton {
                            objectName: "editArtist"
                            visible: !page.artists.editing
                            text: qsTr("编辑")
                            compact: true
                            implicitWidth: implicitContentWidth
                            enabled: page.artists.canEdit
                            onClicked: page.artists.beginEdit()
                        }
                        Row {
                            visible: page.artists.editing
                            spacing: Theme.artistStyleSpacing
                            UiButton { objectName: "saveArtist"; compact: true; implicitWidth: implicitContentWidth; primary: true; text: page.artists.saving ? qsTr("保存中") : qsTr("保存"); enabled: page.artists.dirty && !page.artists.saving; onClicked: page.artists.save() }
                            UiButton { objectName: "cancelArtist"; compact: true; implicitWidth: implicitContentWidth; text: qsTr("取消"); enabled: !page.artists.saving; onClicked: page.artists.cancelEdit() }
                        }
                    }
                }
                Item {
                    Layout.preferredWidth: Math.min(right.width, Theme.artistContentWidth)
                    Layout.fillHeight: true
                    BusyIndicator { anchors.centerIn: parent; running: page.artists.loadingProfile; visible: running }
                    ArtistDetails {
                        anchors.fill: parent
                        artists: page.artists
                        library: page.library
                        visible: !page.artists.editing && !page.artists.loadingProfile && !page.artists.failed
                    }
                    ArtistEditor { anchors.fill: parent; library: page.library; artists: page.artists; visible: page.artists.editing }
                }
            }
            UiButton {
                objectName: "retryArtists"
                anchors.centerIn: parent
                visible: page.artists.failed
                text: qsTr("重试")
                onClicked: page.artists.retry()
            }
        }
    }
}
