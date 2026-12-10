import QtQuick
import QtQuick.Controls.Basic
import Asteria

TextArea {
    color: Theme.text
    placeholderTextColor: Theme.mutedText
    selectionColor: Theme.textSelection
    selectedTextColor: Theme.selectedInputText
    font.family: Theme.uiFontFamily
    font.pixelSize: Theme.textSize
    font.hintingPreference: Font.PreferFullHinting
    renderType: TextEdit.NativeRendering
    textFormat: TextEdit.PlainText
    wrapMode: TextEdit.Wrap
    selectByMouse: true
    padding: 8
    background: null
}
