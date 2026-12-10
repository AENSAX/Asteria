pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtMultimedia
import Asteria

Item {
    id: viewer
    required property url source
    signal errorOccurred(string message)

    function timeText(milliseconds: real): string {
        const seconds = Math.max(0, Math.floor(milliseconds / 1000))
        const minutes = Math.floor(seconds / 60)
        return minutes + ":" + String(seconds % 60).padStart(2, "0")
    }

    MediaPlayer {
        id: player
        objectName: "videoPlayer"
        source: viewer.source
        videoOutput: output
        audioOutput: AudioOutput { id: audio; volume: 0.7 }
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.LoadedMedia)
                play()
        }
        onErrorOccurred: (error, errorString) => viewer.errorOccurred(qsTr("视频播放失败：%1").arg(errorString))
    }

    VideoOutput {
        id: output
        anchors.fill: parent
        anchors.bottomMargin: controls.height + 8
        fillMode: VideoOutput.PreserveAspectFit
        TapHandler { onTapped: playButton.clicked() }
    }

    RowLayout {
        id: controls
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.controlHeight
        spacing: 8

        UiButton {
            id: playButton
            text: player.playbackState === MediaPlayer.PlayingState ? qsTr("暂停") : qsTr("播放")
            onClicked: {
                if (player.playbackState === MediaPlayer.PlayingState) player.pause()
                else player.play()
            }
        }
        Slider {
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, player.duration)
            value: Number(player.position)
            enabled: player.seekable
            Accessible.name: qsTr("播放进度")
            onMoved: player.position = value
            palette.highlight: Theme.link
        }
        UiText {
            text: viewer.timeText(player.position) + " / " + viewer.timeText(player.duration)
            color: Theme.mutedText
            font.family: Theme.uiFontFamily
            font.pixelSize: Theme.textSize
        }
        UiButton {
            text: audio.muted ? qsTr("取消静音") : qsTr("静音")
            onClicked: audio.muted = !audio.muted
        }
    }

    Component.onDestruction: player.stop()
}
