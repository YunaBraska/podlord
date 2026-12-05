import QtQuick
import QtQuick.Layouts

RowLayout {
    id: controls
    property string prefix: "workspace"
    spacing: 4
    IconButton {
        objectName: controls.prefix === "technology" ? "technologyAudioMute" : "masterAudioMute"
        glyph: workspace.alerts.muted ? "Mute" : "Volume"
        text: workspace.uiText[workspace.alerts.muted ? "music.unmuteAlerts" : "music.muteAlerts"]
        enabled: !workspace.alerts.busy
        onClicked: workspace.alerts.setPreferences(!workspace.alerts.muted, workspace.alerts.reducedMotion)
    }
    IconButton {
        objectName: controls.prefix === "technology" ? "technologyMusicButton" : "workspaceMusicButton"
        glyph: workspace.music.playing ? "Pause" : "Play"
        text: workspace.uiText[workspace.music.playing ? "music.pause" : "music.play"]
        activeIndicator: workspace.music.playing
        onClicked: workspace.music.playing ? workspace.music.pause() : workspace.music.play()
    }
}
