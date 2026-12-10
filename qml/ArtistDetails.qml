pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiScrollView {
    id: details
    objectName: "artistDetails"
    required property ArtistController artists
    required property LibraryController library
    property double displayedId: 0
    clip: true
    contentWidth: availableWidth
    Connections {
        target: details.artists
        function onSelectionChanged() {
            if (details.displayedId !== details.artists.selectedId) {
                details.displayedId = details.artists.selectedId
                details.contentItem.contentY = 0
            }
        }
    }
    Column {
        width: details.availableWidth
        spacing: Theme.artistSectionSpacing
        Column {
            width: parent.width
            spacing: Theme.artistFieldSpacing
            visible: (details.artists.profile.styles || []).length > 0
            UiSectionTitle { text: qsTr("风格标签") }
            Flow {
                width: parent.width
                spacing: Theme.artistStyleSpacing
                Repeater {
                    model: details.artists.profile.styles || []
                    delegate: UiText { required property string modelData; text: modelData; width: Math.min(implicitWidth, parent.width); wrapMode: Text.WrapAnywhere }
                }
            }
        }
        Column {
            width: parent.width
            spacing: Theme.artistFieldSpacing
            visible: (details.artists.profile.homepages || []).length > 0
            UiSectionTitle { text: qsTr("主页") }
            Repeater {
                model: details.artists.profile.homepages || []
                delegate: Row {
                    id: homepage
                    required property var modelData
                    required property int index
                    width: parent.width
                    spacing: Theme.artistFieldSpacing
                    UiText {
                        id: homepageLabel
                        visible: homepage.modelData.label.length > 0
                        text: homepage.modelData.label
                        color: Theme.mutedText
                        width: Math.min(implicitWidth, homepage.width / 3)
                        wrapMode: Text.WrapAnywhere
                    }
                    UiButton {
                        objectName: "artist-homepage-" + parent.index
                        width: Math.max(0, homepage.width - (homepageLabel.visible ? homepageLabel.width + homepage.spacing : 0))
                        compact: true
                        wrapText: true
                        horizontalAlignment: Text.AlignLeft
                        text: parent.modelData.url
                        opensExternal: true
                        enabled: !details.library.editing
                        onClicked: details.artists.openHomepage(parent.index)
                    }
                }
            }
        }
        Column {
            width: parent.width
            spacing: Theme.artistFieldSpacing
            visible: (details.artists.profile.workTags || []).length > 0
            UiSectionTitle { text: qsTr("作品标签") }
            Repeater {
                model: details.artists.profile.workTags || []
                delegate: TagLink {
                    required property var modelData
                    objectName: "artist-work-tag-" + modelData.id
                    library: details.library
                    tag: modelData.name
                    tagId: modelData.id
                    width: parent.width
                    wrapText: true
                    horizontalAlignment: Text.AlignLeft
                    enabled: modelData.fileCount > 0 && !details.library.editing && !details.library.busy && !details.library.importing
                }
            }
        }
        Column {
            width: parent.width
            spacing: Theme.artistFieldSpacing
            visible: (details.artists.profile.note || "").length > 0
            UiSectionTitle { text: qsTr("备注") }
            UiText { objectName: "artistNote"; text: details.artists.profile.note || ""; width: parent.width; wrapMode: Text.WrapAnywhere }
        }
    }
}
