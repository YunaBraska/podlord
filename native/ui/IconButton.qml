import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import Podlord.Graphics 1.0

ToolButton {
    id: control
    required property string glyph
    property bool showText: false
    property bool activeIndicator: false
    property bool destructive: false
    property bool quiet: false
    property color glyphColor: destructive ? workspace.appearanceColors.danger : workspace.appearanceColors.text
    readonly property int targetSize: Window.window && (Window.window.width < 900 || Window.window.compactLandscape === true) ? 44 : 32
    implicitWidth: Math.max(targetSize, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(targetSize, implicitContentHeight + topPadding + bottomPadding)
    padding: 6
    Accessible.name: text
    property string tipText: text
    property bool wantsTip: !showText && (iconHover.hovered || visualFocus)
    HoverHandler { id: iconHover; acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad }
    PlainToolTip { target: control; delay: control.visualFocus ? 0 : 700 }
    background: Rectangle {
        radius: workspace.appearanceColors.controlRadius
        color: control.down || control.checked ? workspace.appearanceColors.selection
            : control.hovered ? workspace.appearanceColors.raised : control.quiet ? "transparent" : workspace.appearanceColors.inset
        border.color: control.quiet && !control.activeFocus ? "transparent" : control.destructive ? workspace.appearanceColors.danger
            : control.checked || control.activeIndicator || control.activeFocus
            ? workspace.appearanceColors.accent : workspace.appearanceColors.border
    }
    contentItem: RowLayout {
        spacing: control.glyph !== "" && control.showText ? 6 : 0
        KindGlyph {
            Layout.alignment: Qt.AlignCenter
            Layout.preferredWidth: 18; Layout.preferredHeight: 18
            visible: control.glyph !== ""
            kind: control.glyph
            fill: workspace.appearanceColors.inset
            stroke: control.enabled ? control.glyphColor : workspace.appearanceColors.muted
        }
        Label {
            visible: control.showText
            text: control.text
            textFormat: Text.PlainText
            font: control.font
            color: !control.enabled ? workspace.appearanceColors.muted
                : control.destructive ? workspace.appearanceColors.danger : workspace.appearanceColors.text
        }
    }
}
