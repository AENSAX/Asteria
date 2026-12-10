import QtQuick
import QtQuick.Controls.Basic
import Asteria

ScrollView {
    id: scrollView
    readonly property UiScrollBehavior scrollBehavior: UiScrollBehavior {
        view: scrollView.contentItem as Flickable
    }
}
