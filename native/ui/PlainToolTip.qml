import QtQuick
import QtQuick.Controls

ToolTip {
    id: tip
    property Item target: null
    parent: target
    text: target && target.tipText !== undefined ? target.tipText : ""
    visible: !!target && target.visible && target.wantsTip
    width: Math.min(420 * workspace.textScale, implicitWidth)
    padding: 8
    background: Rectangle {
        radius: workspace.appearanceColors.controlRadius
        color: workspace.appearanceColors.raised
        border.width: 1
        border.color: workspace.appearanceColors.border
    }
    contentItem: Label {
        objectName: "plainTipText"
        text: tip.text
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font: tip.font
        color: workspace.appearanceColors.text
        Accessible.name: text
    }
}
