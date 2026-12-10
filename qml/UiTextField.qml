import QtQuick
import QtQuick.Controls.Basic
import Asteria

TextField {
    implicitHeight: Theme.controlHeight
    color: Theme.text
    placeholderTextColor: Theme.mutedText
    selectionColor: Theme.textSelection
    selectedTextColor: Theme.selectedInputText
    font.family: Theme.uiFontFamily
    font.pixelSize: Theme.textSize
    font.hintingPreference: Font.PreferFullHinting
    renderType: TextInput.NativeRendering
    selectByMouse: true
    padding: 4
    background: UiInputSurface { }
}
