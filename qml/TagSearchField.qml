pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiTextField {
    id: searchInput
    required property LibraryController library
    placeholderText: qsTr("搜索")
    Accessible.name: qsTr("搜索帖子")
    leftPadding: 9
    rightPadding: 30
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter

    text: library.searchText
    Connections {
        target: searchInput.library
        function onSearchChanged() { searchInput.text = searchInput.library.searchText }
    }
    TagCompletion { id: completion; library: searchInput.library; field: searchInput }
    onAccepted: { completion.dismissed = true; library.search(text) }
    Keys.priority: Keys.BeforeItem
    Keys.onPressed: event => completion.handleKey(event)
    UiButton {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 28; height: parent.height
        text: "⌕"
        Accessible.name: qsTr("搜索")
        onClicked: { completion.dismissed = true; searchInput.library.search(searchInput.text) }
    }
}
