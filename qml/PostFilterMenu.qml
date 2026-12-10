pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Asteria

Popup {
    id: menu
    objectName: "postFilterMenu"
    required property LibraryController library
    padding: 10
    margins: 8
    width: Math.max(96, content.implicitWidth + leftPadding + rightPadding)
    height: content.implicitHeight + 20
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    background: Rectangle { color: Theme.surfaceBackground }
    contentItem: ColumnLayout {
        id: content
        spacing: 4
        GridLayout {
            columns: 2
            rowSpacing: 4
            columnSpacing: 12
            Repeater {
                model: menu.library.visibilityFilters
                delegate: UiCheckBox {
                    id: option
                    required property var modelData
                    objectName: "filter-" + option.modelData.value
                    text: option.modelData.label
                    Layout.fillWidth: true
                    enabled: menu.library.ready && !menu.library.busy && !menu.library.editing
                    checked: option.modelData.checked
                    onClicked: menu.library.setVisibilityFilter(option.modelData.value, checked)
                }
            }
        }
        GridLayout {
            columns: 2
            rowSpacing: 4
            columnSpacing: 12
            Repeater {
                model: menu.library.contentRatings.filter(function(r) { return r.value !== "unrated" })
                delegate: UiCheckBox {
                    id: grade
                    required property var modelData
                    objectName: "filter-" + grade.modelData.value
                    text: grade.modelData.label
                    Layout.fillWidth: true
                    enabled: menu.library.ready && !menu.library.busy && !menu.library.editing
                    checked: menu.library.ratingFilter.indexOf(grade.modelData.value) >= 0
                    onClicked: menu.library.setRatingEnabled(grade.modelData.value, checked)
                }
            }
        }
    }
}
