pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiScrollView {
    id: editor
    objectName: "artistEditor"
    required property ArtistController artists
    required property LibraryController library
    clip: true
    contentWidth: availableWidth
    Loader {
        width: editor.availableWidth
        active: editor.artists.editing
        sourceComponent: Column {
            spacing: Theme.artistSectionSpacing
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("名称") }
                UiTextField {
                    objectName: "editArtistName"
                    width: parent.width
                    maximumLength: 256
                    text: editor.artists.draftName
                    readOnly: editor.artists.saving
                    onTextEdited: editor.artists.draftName = text
                }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("风格标签") }
                UiTextField {
                    objectName: "editArtistStyles"
                    width: parent.width
                    maximumLength: 4096
                    text: editor.artists.draftStyles
                    readOnly: editor.artists.saving
                    onTextEdited: editor.artists.draftStyles = text
                }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("主页") }
                Repeater {
                    model: editor.artists.homepageRows
                    delegate: Flow {
                        id: homepage
                        required property int modelData
                        readonly property bool inlineFields: width >= Theme.artistHomepageInlineWidth
                        width: parent.width
                        spacing: Theme.artistFieldSpacing
                        UiTextField {
                            id: labelField
                            objectName: "editArtistHomepageLabel-" + homepage.modelData
                            width: homepage.inlineFields ? Theme.artistHomepageLabelWidth : homepage.width
                            maximumLength: 64
                            placeholderText: qsTr("名称")
                            text: editor.artists.homepageValue(homepage.modelData, "label")
                            readOnly: editor.artists.saving
                            onTextEdited: editor.artists.setHomepageValue(homepage.modelData, "label", text)
                        }
                        UiTextField {
                            objectName: "editArtistHomepageUrl-" + homepage.modelData
                            width: Math.max(0, homepage.width - removeButton.width - homepage.spacing
                                - (homepage.inlineFields ? labelField.width + homepage.spacing : 0))
                            maximumLength: 2048
                            placeholderText: qsTr("网址")
                            text: editor.artists.homepageValue(homepage.modelData, "url")
                            readOnly: editor.artists.saving
                            onTextEdited: editor.artists.setHomepageValue(homepage.modelData, "url", text)
                        }
                        UiButton { id: removeButton; text: qsTr("移除"); enabled: !editor.artists.saving; onClicked: editor.artists.removeHomepage(homepage.modelData) }
                    }
                }
                UiButton { objectName: "addArtistHomepage"; text: qsTr("添加主页"); horizontalAlignment: Text.AlignLeft; enabled: !editor.artists.saving && editor.artists.homepageRows.length < 16; onClicked: editor.artists.addHomepage() }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("作品标签") }
                UiTextArea {
                    id: workTags
                    TagCompletion { id: completion; library: editor.library; field: workTags; commaSeparated: true }
                    Keys.priority: Keys.BeforeItem
                    Keys.onPressed: event => completion.handleKey(event)
                    Keys.onShortcutOverride: event => completion.overrideShortcut(event)
                    objectName: "editArtistWorkTags"
                    width: parent.width
                    height: Math.max(Theme.controlHeight * 2, implicitHeight)
                    text: editor.artists.draftWorkTags
                    placeholderText: qsTr("作者:名称, 作者:旧名")
                    readOnly: editor.artists.saving
                    onTextChanged: editor.artists.draftWorkTags = text
                    background: UiInputSurface { }
                }
            }
            Column {
                width: parent.width
                spacing: Theme.artistFieldSpacing
                UiSectionTitle { text: qsTr("备注") }
                UiTextArea {
                    objectName: "editArtistNote"
                    width: parent.width
                    height: Math.max(Theme.controlHeight * 4, implicitHeight)
                    text: editor.artists.draftNote
                    readOnly: editor.artists.saving
                    onTextChanged: editor.artists.draftNote = text
                    background: UiInputSurface { }
                }
            }
            UiButton {
                objectName: "deleteArtist"
                text: qsTr("删除画师")
                visible: !editor.artists.creating
                enabled: !editor.artists.saving
                onClicked: editor.artists.requestDeletion()
            }
        }
    }
}
