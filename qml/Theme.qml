pragma Singleton

import QtQuick

QtObject {
    readonly property int checkBoxSize: 12
    readonly property int checkBoxGap: 8
    property int configuredThumbnailSize: 164
    id: theme
    property var overrides: ({})
    property string configuredFontFamily: "Noto Sans SC"
    property int configuredFontPixelSize: 13
    function colorFor(key, fallback) {
        return theme.overrides[key] === undefined ? fallback : theme.overrides[key]
    }
    readonly property var defaultNamespaceColors: ({ "作品": "#7EAFE0", "作者": "#D8BD75" })
    function namespaceDefaultColor(name) {
        if (name.length === 0) return theme.text
        if (Object.prototype.hasOwnProperty.call(theme.defaultNamespaceColors, name))
            return theme.defaultNamespaceColors[name]
        let hash = 0
        for (let i = 0; i < name.length; ++i) hash = (hash * 31 + name.charCodeAt(i)) | 0
        return Qt.hsla(((hash % 360 + 360) % 360) / 360, 0.5, 0.72, 1)
    }
    function namespaceColor(name) { return theme.colorFor("namespace:" + name, theme.namespaceDefaultColor(name)) }
    function tagColor(tag) {
        const colon = tag.indexOf(":")
        return theme.namespaceColor(colon < 0 ? "" : tag.slice(0, colon).trim())
    }
    function ratingColor(rating) {
        return rating === "unrated" ? theme.ratingUnratedBorder
             : rating === "explicit" ? theme.ratingExplicitBorder
             : rating === "questionable" ? theme.ratingQuestionableBorder
             : rating === "sensitive" ? theme.ratingSensitiveBorder : theme.ratingGeneralBorder
    }
    readonly property var colorOptions: [
        {key: "windowBackground", label: qsTr("窗口背景")},
        {key: "titleBarBackground", label: qsTr("标题栏背景")},
        {key: "surfaceBackground", label: qsTr("辅助背景")},
        {key: "inputBackground", label: qsTr("输入框背景")},
        {key: "text", label: qsTr("正文")},
        {key: "sectionTitleText", label: qsTr("分组标题")},
        {key: "mutedText", label: qsTr("次要文字")},
        {key: "accent", label: qsTr("强调色")},
        {key: "link", label: qsTr("操作文字")},
        {key: "linkHover", label: qsTr("悬停文字")},
        {key: "selectedText", label: qsTr("选中操作文字")},
        {key: "selectedHoverText", label: qsTr("选中悬停文字")},
        {key: "textSelection", label: qsTr("文字选区")},
        {key: "selectedInputText", label: qsTr("选区文字")},
        {key: "inputBorder", label: qsTr("输入框边框")},
        {key: "focus", label: qsTr("键盘焦点")},
        {key: "thumbnailSelection", label: qsTr("文件选中框")},
        {key: "trashOverlay", label: qsTr("回收站滤镜")},
        {key: "importExcludedOverlay", label: qsTr("导入排除滤镜")},
        {key: "ratingGeneralBorder", label: qsTr("普通分级边框")},
        {key: "ratingUnratedBorder", label: qsTr("未分级边框")},
        {key: "ratingSensitiveBorder", label: qsTr("敏感分级边框")},
        {key: "ratingQuestionableBorder", label: qsTr("高度敏感分级边框")},
        {key: "ratingExplicitBorder", label: qsTr("露骨分级边框")},
        {key: "progressTrack", label: qsTr("进度轨道")},
        {key: "captionInk", label: qsTr("窗口按钮图标")},
        {key: "errorText", label: qsTr("错误文字")},
        {key: "warningText", label: qsTr("警告文字")}
    ]
    // Keep the navigation row and content on the same quiet canvas.
    readonly property color windowBackground: colorFor("windowBackground", "#272c32")
    readonly property color titleBarBackground: colorFor("titleBarBackground", windowBackground)
    readonly property color surfaceBackground: colorFor("surfaceBackground", "#34383e")
    readonly property color text: colorFor("text", "#d7dde5")
    readonly property color sectionTitleText: colorFor("sectionTitleText", "#c7cbd1")
    readonly property color mutedText: colorFor("mutedText", "#94a0ad")
    readonly property color inputBackground: colorFor("inputBackground", "#22272d")
    readonly property color inputBorder: colorFor("inputBorder", "#4b5663")
    readonly property color accent: colorFor("accent", "#a69fd1")
    readonly property color textSelection: colorFor("textSelection", Qt.tint(windowBackground, Qt.rgba(accent.r, accent.g, accent.b, 0.35)))
    readonly property color selectedInputText: colorFor("selectedInputText", "#f5f2fa")
    readonly property color errorText: colorFor("errorText", "#f0a09a")
    readonly property color warningText: colorFor("warningText", "#dfc08c")
    readonly property color progressTrack: colorFor("progressTrack", "#3a424d")

    readonly property color link: colorFor("link", accent)
    readonly property color linkHover: colorFor("linkHover", Qt.tint(accent, Qt.rgba(1, 1, 1, 0.2)))
    readonly property color selectedText: colorFor("selectedText", Qt.tint(accent, Qt.rgba(1, 1, 1, 0.4)))
    readonly property color selectedHoverText: colorFor("selectedHoverText", Qt.tint(accent, Qt.rgba(1, 1, 1, 0.6)))
    readonly property color focus: colorFor("focus", accent)
    readonly property color thumbnailSelection: colorFor("thumbnailSelection", accent)
    readonly property color trashOverlay: colorFor("trashOverlay", windowBackground)
    readonly property real trashOverlayOpacity: 0.45
    readonly property color importExcludedOverlay: colorFor("importExcludedOverlay", windowBackground)
    readonly property real importExcludedOverlayOpacity: 0.7
    readonly property color ratingGeneralBorder: colorFor("ratingGeneralBorder", "#85b693")
    readonly property color ratingUnratedBorder: colorFor("ratingUnratedBorder", "#94a0ad")
    readonly property color ratingSensitiveBorder: colorFor("ratingSensitiveBorder", "#d2b478")
    readonly property color ratingQuestionableBorder: colorFor("ratingQuestionableBorder", "#d99b68")
    readonly property color ratingExplicitBorder: colorFor("ratingExplicitBorder", "#d58a92")
    // Above grid selection (10/11) and file-order gestures (30).
    readonly property int scrollBarLayer: 40
    readonly property int wheelStep: Math.ceil(textMetrics.height) * 3
    readonly property int orderPreviewSize: 80
    readonly property int orderScrollMargin: 32
    readonly property int orderScrollStep: 16
    readonly property int orderMarkerWidth: 2
    readonly property int thumbnailFrameWidth: 2
    readonly property int thumbnailSelectionGap: 1

    readonly property color captionInk: colorFor("captionInk", "#bdc8d4")

    readonly property string uiFontFamily: configuredFontFamily
    readonly property int textSize: configuredFontPixelSize
    readonly property int navigationSize: textSize
    readonly property int sectionTitleSize: textSize + 1
    readonly property FontMetrics textMetrics: FontMetrics {
        font.family: theme.uiFontFamily
        font.pixelSize: theme.textSize
        font.bold: true
    }
    readonly property int compactControlHeight: Math.ceil(textMetrics.height) + 2
    readonly property int informationTextPadding: 1
    readonly property int sidebarRowSpacing: 2
    readonly property int sidebarHeadingSpacing: 4
    readonly property int controlHeight: Math.max(28, Math.ceil(textMetrics.height) + 8)
    readonly property int titleBarHeight: Math.max(40, controlHeight + 12)
    readonly property int secondaryMenuBarHeight: controlHeight
    readonly property int secondaryMenuInset: 8
    readonly property int secondaryMenuSpacing: 12
    readonly property int pageSidebarWidth: 224
    readonly property int tagCountColumnWidth: Math.max(56, textSize * 4)
    readonly property int artistContentWidth: 600
    readonly property int artistSectionSpacing: 16
    readonly property int artistFieldSpacing: 4
    readonly property int artistStyleSpacing: 8
    readonly property int artistHomepageLabelWidth: 120
    readonly property int artistHomepageInlineWidth: 480
    readonly property int pageMargin: 12
    readonly property int pageTopMargin: 24
    readonly property int pageColumnSpacing: 24
    readonly property int captionButtonWidth: 34
}
