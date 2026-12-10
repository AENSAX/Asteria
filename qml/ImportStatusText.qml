pragma ComponentBehavior: Bound
import QtQuick
import Asteria

UiText {
    required property string status
    text: status === "added" ? qsTr("已导入")
        : status === "duplicate" ? qsTr("重复")
        : status === "failed" ? qsTr("失败")
        : status === "unprocessed" ? qsTr("未处理") : ""
    color: status === "failed" ? Theme.errorText : Theme.mutedText
}
