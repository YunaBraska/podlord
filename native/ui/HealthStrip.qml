import QtQuick
import QtQuick.Controls

Rectangle {
    id: strip
    width: 6
    color: workspace.appearanceColors.inset
    Column {
        objectName: "sessionHealthSegments"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height * (workspace.initialSyncComplete ? 1 : Math.max(0, Math.min(0.99, workspace.loadingProgress)))
        Repeater {
            model: [{name: "critical", count: workspace.healthSummary.critical || 0, color: "#FF5C5C"},
                {name: "warning", count: workspace.healthSummary.warning || 0, color: "#FFE866"},
                {name: "healthy", count: workspace.healthSummary.healthy || 0, color: "#7DFFC3"}]
            Rectangle {
                required property var modelData
                objectName: "sessionHealth_" + modelData.name
                width: parent.width
                height: workspace.healthSummary.total > 0 ? parent.height * modelData.count / workspace.healthSummary.total : 0
                color: modelData.color
            }
        }
    }
    readonly property bool initiallyLoading: !workspace.initialSyncComplete && workspace.syncLoading
    Accessible.role: Accessible.StaticText
    Accessible.name: initiallyLoading
        ? workspace.uiText["status.loadingResources"] + " " + Math.round(workspace.loadingProgress * 100) + "%"
        : "Context health: " + (workspace.healthSummary.healthy || 0) + " healthy, "
            + (workspace.healthSummary.warning || 0) + " warnings, " + (workspace.healthSummary.critical || 0) + " errors"
    PlainToolTip { target: strip; visible: healthHover.hovered; text: workspace.authenticationRunning ? "Authentication in progress." : strip.Accessible.name }
    HoverHandler { id: healthHover }
}
