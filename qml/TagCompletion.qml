pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Asteria

Item {
    id: completion
    required property LibraryController library
    required property var field
    property bool commaSeparated: false
    property int suggestionIndex: -1
    property bool dismissed: true
    property bool choosing: false

    function overrideShortcut(event): void {
        if (event.key === Qt.Key_Escape && suggestions.visible) event.accepted = true
    }

    function tokenRange(): var {
        const text = field.text
        const cursor = field.cursorPosition
        let start = 0, end = cursor
        if (commaSeparated) {
            for (let i = 0; i < cursor; ++i)
                if (/[,，\r\n]/.test(text[i])) start = i + 1
            while (end < text.length && !/[,，\r\n]/.test(text[end])) ++end
            while (start < end && /\s/.test(text[start])) ++start
            while (end > start && /\s/.test(text[end - 1])) --end
        } else {
            let quoted = false, escaped = false
            for (let i = 0; i < cursor; ++i) {
                const ch = text[i]
                if (escaped) { escaped = false; continue }
                if (ch === "\\" && quoted) { escaped = true; continue }
                if (ch === '"') quoted = !quoted
                else if (!quoted && /[\s()&|!]/.test(ch)) start = i + 1
            }
            if (text[start] === "-") ++start
            while (end < text.length) {
                const ch = text[end]
                if (!quoted && /[\s()&|!]/.test(ch)) break
                if (escaped) escaped = false
                else if (ch === "\\" && quoted) escaped = true
                else if (ch === '"') quoted = !quoted
                ++end
            }
        }
        return {start: start, end: Math.max(start, end)}
    }
    function schedule(): void {
        if (choosing || !field.activeFocus || field.readOnly) return
        dismissed = true
        delay.restart()
    }
    function updateSuggestions(): void {
        if (!field.activeFocus || field.readOnly) return
        const range = tokenRange()
        let prefix = field.text.slice(range.start, field.cursorPosition).trim()
        // Unquoted import: is a search condition; quoted forms remain ordinary tags.
        if (!commaSeparated && /^import:/i.test(prefix)) prefix = ""
        if (!commaSeparated && prefix[0] === '"') prefix = prefix.slice(1).replace(/\\(.)/g, "$1")
        suggestionIndex = -1
        dismissed = false
        library.suggestTags(prefix)
    }
    function choose(value: string): void {
        choosing = true
        delay.stop()
        const range = tokenRange()
        const replacement = commaSeparated ? value : '"' + value.replace(/\\/g, "\\\\").replace(/"/g, '\\"') + '"'
        const suffix = field.text.slice(range.end)
        const separator = !commaSeparated && suffix.length === 0 ? " " : ""
        field.text = field.text.slice(0, range.start) + replacement + separator + suffix
        field.cursorPosition = range.start + replacement.length + separator.length
        dismissed = true
        field.forceActiveFocus()
        choosing = false
    }
    function handleKey(event): void {
        event.accepted = false
        if (event.key === Qt.Key_Escape && suggestions.visible) { dismissed = true; event.accepted = true }
        if (!suggestions.visible) return
        if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
            suggestionIndex = Math.max(0, Math.min(library.tagSuggestions.length - 1,
                suggestionIndex + (event.key === Qt.Key_Down ? 1 : -1)))
            list.positionViewAtIndex(suggestionIndex, ListView.Contain)
            event.accepted = true
        } else if (event.key === Qt.Key_Tab || ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                   && (commaSeparated || suggestionIndex >= 0))) {
            choose(library.tagSuggestions[Math.max(0, suggestionIndex)])
            event.accepted = true
        }
    }
    Connections {
        target: completion.field
        function onTextChanged() { completion.schedule() }
        function onCursorPositionChanged() { completion.schedule() }
        function onActiveFocusChanged() {
            if (completion.field.activeFocus) completion.schedule()
            else { delay.stop(); completion.dismissed = true; completion.library.suggestTags("") }
        }
    }
    Timer { id: delay; interval: 150; onTriggered: completion.updateSuggestions() }
    Popup {
        id: suggestions
        objectName: "tagSuggestionsPopup"
        parent: completion.field
        y: Math.min(completion.field.height, completion.field.cursorRectangle.y + completion.field.cursorRectangle.height) + 3
        width: completion.field.width
        height: Math.min(220, list.contentHeight + 8)
        padding: 4
        margins: 8
        visible: completion.field.activeFocus && !completion.field.readOnly && !completion.dismissed
                 && completion.library.tagSuggestions.length > 0
        focus: false
        closePolicy: Popup.NoAutoClose
        background: Rectangle { color: Theme.surfaceBackground }
        contentItem: ListView {
            id: list
            readonly property UiScrollBehavior directScroll: UiScrollBehavior { view: list }
            clip: true
            model: completion.library.tagSuggestions
            currentIndex: completion.suggestionIndex
            delegate: TagButton {
                required property string modelData
                required property int index
                focusPolicy: Qt.NoFocus
                width: list.width
                height: Math.max(Theme.controlHeight, implicitContentHeight)
                wrapText: true
                horizontalAlignment: Text.AlignLeft
                tag: modelData
                primary: index === completion.suggestionIndex
                onClicked: completion.choose(modelData)
            }
        }
    }
}
