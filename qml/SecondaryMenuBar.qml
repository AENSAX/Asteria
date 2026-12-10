pragma ComponentBehavior: Bound
import QtQuick
import Asteria

Rectangle {
    id: bar
    objectName: "secondaryMenuBar"

    required property LibraryController library
    required property string currentSection
    required property string settingsSection
    readonly property bool popupOpen: postViewMenu.visible || postSortMenu.visible || filterMenu.visible
                                      || tagRangeMenu.visible || tagSortMenu.visible
    signal filesRequested()
    signal folderRequested()
    signal settingsSelected(string section)
    function closePopups(): void {
        if (postViewMenu) postViewMenu.close()
        if (postSortMenu) postSortMenu.close()
        if (filterMenu) filterMenu.close()
        if (tagRangeMenu) tagRangeMenu.close()
        if (tagSortMenu) tagSortMenu.close()
    }
    onCurrentSectionChanged: closePopups()
    Connections {
        target: bar.library
        function onEditChanged() { if (bar.library.editing) bar.closePopups() }
        function onStateChanged() { if (bar.library.busy || bar.library.importing) bar.closePopups() }
    }

    height: Theme.secondaryMenuBarHeight
    color: Theme.surfaceBackground

    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.secondaryMenuInset
        height: Theme.secondaryMenuBarHeight
        spacing: Theme.secondaryMenuSpacing
        visible: bar.currentSection === qsTr("帖子")

        UiMenuButton {
            id: postViewButton
            objectName: "postViewButton"
            text: bar.library.detailView ? qsTr("详情") : qsTr("网格")
            enabled: !bar.library.editing && !bar.library.busy
            onClicked: postViewMenu.visible ? postViewMenu.close() : postViewMenu.open()
            onEnabledChanged: if (!enabled) postViewMenu.close()
            UiChoiceMenu {
                id: postViewMenu
                objectName: "postViewMenu"
                y: postViewButton.height
                enabled: postViewButton.enabled
                currentValue: bar.library.detailView ? "detail" : "grid"
                options: [{value:"grid", label:qsTr("网格"), objectName:"gridViewButton"},
                          {value:"detail", label:qsTr("详情"), objectName:"detailViewButton"}]
                onChosen: value => value === "grid" ? bar.library.showGrid() : bar.library.showDetails()
            }
        }
        UiMenuButton {
            id: postSortButton
            objectName: "postOrderButton"
            text: bar.library.postSortOrder === "imported" ? qsTr("导入时间")
                : bar.library.postSortOrder === "tag-count" ? qsTr("标签数量")
                : bar.library.postSortOrder === "random" ? qsTr("随机排序") : qsTr("自定义顺序")
            enabled: bar.library.ready && !bar.library.busy && !bar.library.editing && !bar.library.importing
            onClicked: postSortMenu.visible ? postSortMenu.close() : postSortMenu.open()
            UiChoiceMenu {
                id: postSortMenu
                objectName: "postSortMenu"
                y: postSortButton.height
                enabled: postSortButton.enabled
                currentValue: bar.library.postSortOrder
                options: [{value:"imported", label:qsTr("导入时间"), objectName:"sortByImportTime"},
                          {value:"tag-count", label:qsTr("标签数量"), objectName:"sortByTagCount"},
                          {value:"random", label:qsTr("随机排序"), objectName:"sortRandomly"},
                          {value:"manual", label:qsTr("自定义顺序"), objectName:"sortManually"},
                          {value:"adjust-manual", label:bar.library.ordering ? qsTr("完成调整") : qsTr("调整顺序"), objectName:"adjustManualOrder"}]
                onChosen: value => {
                    if (value === "adjust-manual") bar.library.setOrdering(!bar.library.ordering)
                    else bar.library.postSortOrder = value
                }
            }
        }
        UiMenuButton {
            id: filterButton
            objectName: "postFilterButton"
            text: qsTr("筛选")
            enabled: bar.library.ready && !bar.library.busy && !bar.library.editing
            onClicked: filterMenu.visible ? filterMenu.close() : filterMenu.open()
            PostFilterMenu {
                id: filterMenu
                y: filterButton.height
                library: bar.library
            }
        }

    }
    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.secondaryMenuInset
        height: Theme.secondaryMenuBarHeight
        spacing: Theme.secondaryMenuSpacing
        visible: bar.currentSection === qsTr("导入")
        UiMenuButton {
            objectName: "importAddFiles"
            text: qsTr("添加文件")
            opensExternal: true
            enabled: bar.library.imports.canAdd
            onClicked: bar.filesRequested()
        }
        UiMenuButton {
            objectName: "importAddFolder"
            text: qsTr("添加文件夹")
            opensExternal: true
            enabled: bar.library.imports.canAdd
            onClicked: bar.folderRequested()
        }
        UiMenuButton {
            objectName: "importClear"
            text: bar.library.imports.scanning ? qsTr("取消并清空") : qsTr("清空")
            enabled: (!bar.library.importing && !bar.library.imports.running && !bar.library.imports.working
                      && bar.library.imports.total > 0) || bar.library.imports.scanning
            onClicked: bar.library.imports.clear()
        }
    }
    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.secondaryMenuInset
        height: Theme.secondaryMenuBarHeight
        spacing: Theme.secondaryMenuSpacing
        visible: bar.currentSection === qsTr("画师")
        UiMenuButton {
            objectName: "artistDetailsMenuButton"
            text: qsTr("资料")
            primary: !bar.library.artists.creating
            enabled: !bar.library.artists.creating
        }
        UiMenuButton {
            objectName: "createArtistButton"
            text: qsTr("创建")
            primary: bar.library.artists.creating
            enabled: bar.library.artists.creating || bar.library.artists.canCreate
            onClicked: if (!bar.library.artists.creating) bar.library.artists.beginCreate()
        }
    }
    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.secondaryMenuInset
        height: Theme.secondaryMenuBarHeight
        spacing: Theme.secondaryMenuSpacing
        visible: bar.currentSection === qsTr("标签")
        UiMenuButton { text: qsTr("目录"); primary: true }
        UiMenuButton {
            id: tagRangeButton
            objectName: "tagRangeButton"
            text: bar.library.tags.unusedOnly ? qsTr("无文件关联") : qsTr("全部标签")
            enabled: bar.library.ready && !bar.library.editing && !bar.library.busy && !bar.library.importing
            onClicked: tagRangeMenu.open()
            UiChoiceMenu {
                id: tagRangeMenu
                y: tagRangeButton.height
                enabled: tagRangeButton.enabled
                currentValue: bar.library.tags.unusedOnly ? "unused" : "all"
                options: [{value:"all", label:qsTr("全部标签")}, {value:"unused", label:qsTr("无文件关联")}]
                onChosen: value => bar.library.tags.unusedOnly = value === "unused"
            }
        }
        UiMenuButton {
            id: tagSortButton
            objectName: "tagSortButton"
            text: bar.library.tags.sortOrder === "name" ? qsTr("名称") : bar.library.tags.sortOrder === "files" ? qsTr("文件数量") : qsTr("创建顺序")
            enabled: bar.library.ready && !bar.library.editing && !bar.library.busy && !bar.library.importing
            onClicked: tagSortMenu.open()
            UiChoiceMenu {
                id: tagSortMenu
                y: tagSortButton.height
                enabled: tagSortButton.enabled
                currentValue: bar.library.tags.sortOrder
                options: [{value:"created", label:qsTr("创建顺序")}, {value:"name", label:qsTr("名称")}, {value:"files", label:qsTr("文件数量")}]
                onChosen: value => bar.library.tags.sortOrder = value
            }
        }
    }
    Row {
        anchors.left: parent.left
        anchors.leftMargin: Theme.secondaryMenuInset
        height: Theme.secondaryMenuBarHeight
        spacing: Theme.secondaryMenuSpacing
        visible: bar.currentSection === qsTr("设置")
        UiMenuButton {
            objectName: "appearanceMenuButton"
            text: qsTr("外观")
            primary: bar.settingsSection === "appearance"
            onClicked: bar.settingsSelected("appearance")
        }
        UiMenuButton {
            text: qsTr("存储")
            primary: bar.settingsSection === "storage"
            onClicked: bar.settingsSelected("storage")
        }
        UiMenuButton {
            objectName: "aiSettingsMenu"
            text: qsTr("人工智能")
            primary: bar.settingsSection === "ai"
            onClicked: bar.settingsSelected("ai")
        }
    }

}
