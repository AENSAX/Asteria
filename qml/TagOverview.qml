pragma ComponentBehavior: Bound
import QtQuick
import Asteria

Item {
    id: overview
    required property LibraryController library
    readonly property int capacity: Math.max(0, Math.min(1000,
        Math.floor((rows.height + Theme.sidebarRowSpacing) / (Theme.compactControlHeight + Theme.sidebarRowSpacing))))

    UiSectionTitle {
        id: heading
        width: parent.width
        text: qsTr("标签")
    }
    Item {
        id: rows
        objectName: "overviewTagRows"
        y: heading.height + Theme.sidebarHeadingSpacing
        height: Math.max(0, overview.height - y)
        width: parent.width
        clip: true

        Column {
            width: parent.width
            spacing: Theme.sidebarRowSpacing
            Repeater {
                model: overview.library.sidebarTags
                delegate: TagLink {
                    required property string modelData
                    required property int index
                    readonly property bool fits: y + height <= rows.height
                    objectName: "overview-tag-" + index
                    width: rows.width
                    library: overview.library
                    tag: modelData
                    // Opacity retains the ordered layout; only whole rows can interact.
                    opacity: fits ? 1 : 0
                    enabled: fits && library.ready && !library.busy && !library.editing && !library.importing
                    focusPolicy: fits ? Qt.StrongFocus : Qt.NoFocus
                    Accessible.ignored: !fits
                }
            }
        }
    }
}
