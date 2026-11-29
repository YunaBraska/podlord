import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Podlord.Graphics 1.0

ColumnLayout {
    id: root
    property var files: workspace.containerFiles
    spacing: 8

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 2
            Label { text: "Pod"; color: workspace.appearanceColors.muted }
            ComboBox {
                id: pod
                objectName: "filesPod"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                model: workspace.filePods
                textRole: "name"
                valueRole: "path"
                Accessible.name: "Pod"
                onActivated: if (container.currentText !== "") workspace.openContainerFiles(currentValue, container.currentText)
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 2
            Label { text: workspace.uiText["logs.container"]; color: workspace.appearanceColors.muted }
            ComboBox {
                id: container
                objectName: "filesContainer"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                model: workspace.fileContainers(pod.currentValue || "")
                Accessible.name: workspace.uiText["logs.container"]
                onActivated: workspace.openContainerFiles(pod.currentValue, currentText)
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.files !== null
        spacing: 6
        IconButton {
            objectName: "filesUp"
            glyph: "Previous"
            text: root.files && root.files.previewName !== "" ? workspace.uiText["files.back"] : workspace.uiText["files.up"]
            enabled: root.files && !root.files.busy && (root.files.previewName !== "" || root.files.directory !== "/")
            onClicked: if (root.files.previewName !== "") root.files.closePreview(); else root.files.up()
        }
        SelectableText {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.files ? root.files.directory + (root.files.previewName !== ""
                ? (root.files.directory === "/" ? "" : "/") + root.files.previewName : "") : "/"
            wrapMode: TextEdit.NoWrap
            clip: true
            color: workspace.appearanceColors.accent
        }
        BusyIndicator {
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            visible: root.files && root.files.busy
            running: visible
            Accessible.name: workspace.uiText["files.loading"]
        }
        IconButton {
            objectName: "filesRefresh"
            glyph: "Reset"
            text: workspace.uiText["files.refresh"]
            visible: root.files && root.files.previewName === ""
            enabled: root.files && !root.files.busy
            onClicked: root.files.refresh()
        }
    }

    SelectableText {
        Layout.fillWidth: true
        visible: workspace.filePods.length === 0 || (root.files && (root.files.status !== ""
            || (root.files.previewName === "" && !root.files.busy && root.files.entries.length === 0)))
        text: workspace.filePods.length === 0 ? workspace.uiText["files.noPod"]
            : root.files && root.files.status === "files.download" ? workspace.uiText["files.download"] + "…"
            : root.files && root.files.status !== "" ? (workspace.uiText[root.files.status] || "")
            : workspace.uiText["files.empty"]
        color: root.files && (root.files.status === "files.execFailed" || root.files.status === "files.targetChanged"
            || root.files.status === "files.tooLarge" || root.files.status === "files.saveFailed")
            ? workspace.appearanceColors.danger
            : root.files && root.files.status === "files.saved" ? workspace.appearanceColors.success
            : workspace.appearanceColors.muted
    }

    ListView {
        id: filesList
        objectName: "filesList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 180
        visible: root.files && root.files.previewName === ""
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.files ? root.files.entries : []
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: entry
            required property int index
            required property var modelData
            readonly property bool actionable: modelData.type === "directory" || modelData.type === "file"
            objectName: "filesEntry_" + index
            width: ListView.view.width
            height: 44
            activeFocusOnTab: actionable
            Accessible.role: actionable ? Accessible.Button : Accessible.StaticText
            Accessible.name: actionable
                ? (modelData.type === "directory" ? workspace.uiText["action.open"] : workspace.uiText["files.preview"]) + " " + modelData.name
                : modelData.name
            function activate() {
                if (!root.files || root.files.busy) return
                if (modelData.type === "directory") root.files.browse(modelData.name)
                else if (modelData.type === "file") root.files.preview(modelData.name)
            }
            TapHandler {
                enabled: entry.actionable && root.files && !root.files.busy
                onTapped: { entry.forceActiveFocus(); entry.activate() }
            }
            HoverHandler { id: entryHover; enabled: entry.actionable }
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                    entry.activate(); event.accepted = true
                }
            }
            Rectangle {
                anchors.fill: parent
                color: entry.activeFocus ? workspace.appearanceColors.selection
                    : entryHover.hovered ? workspace.appearanceColors.raised : "transparent"
                border.width: entry.activeFocus ? 1 : 0
                border.color: workspace.appearanceColors.accent
                Rectangle {
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                    height: 1
                    visible: !entry.activeFocus
                    color: workspace.appearanceColors.border
                }
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 10
                KindGlyph {
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    kind: entry.modelData.type === "directory" ? "Folder" : entry.modelData.type === "file" ? "File" : "Link"
                    fill: workspace.appearanceColors.inset
                    stroke: entry.modelData.type === "directory" ? workspace.appearanceColors.accent
                        : entry.actionable ? workspace.appearanceColors.text : workspace.appearanceColors.muted
                }
                SelectableText {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: entry.modelData.name
                    wrapMode: TextEdit.NoWrap
                    clip: true
                    color: entry.actionable ? workspace.appearanceColors.text : workspace.appearanceColors.muted
                    TapHandler {
                        enabled: entry.actionable && root.files && !root.files.busy
                        onTapped: { entry.forceActiveFocus(); entry.activate() }
                    }
                }
                Label {
                    visible: entry.modelData.type === "file" && root.width >= 520
                    text: workspace.uiText["files.preview"]
                    color: workspace.appearanceColors.muted
                }
                KindGlyph {
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    visible: entry.actionable
                    kind: "Next"
                    fill: workspace.appearanceColors.inset
                    stroke: workspace.appearanceColors.accent
                }
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 180
        visible: root.files && root.files.previewName !== ""
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            SelectableText {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: root.files ? root.files.previewName : ""
                font.bold: true
                color: workspace.appearanceColors.accent
                wrapMode: TextEdit.NoWrap
                clip: true
            }
            IconButton {
                objectName: "filesPreviewDownload"
                glyph: "Download"
                showText: root.width >= 520
                text: workspace.uiText["files.download"]
                enabled: root.files && !root.files.busy
                onClicked: root.files.download(root.files.previewName)
            }
        }
        ScrollView {
            id: previewScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            SelectableText {
                objectName: "filesPreviewText"
                width: previewScroll.availableWidth
                text: root.files ? root.files.previewText : ""
                wrapMode: TextEdit.WrapAnywhere
                color: workspace.appearanceColors.text
            }
        }
    }
    Connections {
        target: root.files
        function onDownloadReady() {
            if (root.files) {
                saveDialog.selectedFile = root.files.suggestedSaveUrl
                saveDialog.open()
            }
        }
    }
    FileDialog {
        id: saveDialog
        objectName: "filesSaveDialog"
        fileMode: FileDialog.SaveFile
        title: workspace.uiText["files.download"]
        onAccepted: if (root.files) root.files.save(selectedFile)
        onRejected: if (root.files) root.files.discardDownload()
    }
}
