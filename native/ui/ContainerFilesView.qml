import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Podlord.Graphics 1.0

ColumnLayout {
    id: root
    property var files: workspace.containerFiles
    readonly property bool showSize: width >= 480
    readonly property bool showModified: width >= 660
    readonly property bool showKind: width >= 820
    readonly property int sizeColumnWidth: 96
    readonly property int modifiedColumnWidth: 150
    readonly property int kindColumnWidth: 96
    spacing: 8

    function fileSize(bytes) {
        if (bytes === undefined || bytes === null) return ""
        let value = Number(bytes)
        if (value < 1024) return String(Math.round(value)) + " B"
        const units = ["KiB", "MiB", "GiB"]
        let unit = -1
        do { value /= 1024; ++unit } while (value >= 1024 && unit < units.length - 1)
        return String(value < 10 ? Math.round(value * 10) / 10 : Math.round(value)) + " " + units[unit]
    }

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
                enabled: !root.files || (!root.files.dirty && !root.files.busy)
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
                enabled: !root.files || (!root.files.dirty && !root.files.busy)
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
            enabled: root.files && !root.files.busy && !root.files.dirty && (root.files.previewName !== "" || root.files.directory !== "/")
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
        IconButton {
            objectName: "filesEdit"
            glyph: "Pencil"
            showText: root.width >= 520
            text: workspace.uiText["files.edit"]
            visible: root.files && root.files.previewName !== "" && root.files.previewEditable && !root.files.editing
            enabled: root.files && !root.files.busy
            onClicked: root.files.beginEdit()
        }
        IconButton {
            objectName: "filesSaveEdit"
            glyph: "Save"
            showText: root.width >= 520
            text: workspace.uiText["action.save"]
            visible: root.files && root.files.previewName !== "" && root.files.editing
            enabled: root.files && root.files.dirty && !root.files.busy
            onClicked: root.files.saveEdit()
        }
        IconButton {
            objectName: "filesDiscardEdit"
            glyph: "Close"
            showText: root.width >= 520
            text: workspace.uiText["files.discard"]
            visible: root.files && root.files.previewName !== "" && root.files.editing
            enabled: root.files && !root.files.busy
            onClicked: root.files.discardEdit()
        }
        IconButton {
            objectName: "filesPreviewDownload"
            glyph: "Download"
            showText: root.width >= 520
            text: workspace.uiText["files.download"]
            visible: root.files && root.files.previewName !== "" && !root.files.editing
            enabled: root.files && !root.files.busy
            onClicked: root.files.download(root.files.previewName)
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
        color: root.files && (root.files.status === "files.execFailed" || root.files.status === "files.archiveUnavailable"
            || root.files.status === "files.targetChanged"
            || root.files.status === "files.tooLarge" || root.files.status === "files.saveFailed"
            || root.files.status === "files.editConflict" || root.files.status === "files.editUnavailable"
            || root.files.status === "files.editTooLarge" || root.files.status === "files.editReadOnly"
            || root.files.status === "files.editInvalid")
            ? workspace.appearanceColors.danger
            : root.files && root.files.status === "files.saved" ? workspace.appearanceColors.success
            : workspace.appearanceColors.muted
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.files && root.files.previewName === "" && root.files.treeEntries.length > 0
        Layout.preferredHeight: 28
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        spacing: 10
        Label {
            objectName: "filesColumnName"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: workspace.uiText["files.name"]
            font.bold: true
            color: workspace.appearanceColors.accent
        }
        Label {
            objectName: "filesColumnModified"
            visible: root.showModified
            Layout.preferredWidth: root.modifiedColumnWidth
            Layout.minimumWidth: root.modifiedColumnWidth
            Layout.maximumWidth: root.modifiedColumnWidth
            text: workspace.uiText["files.modified"]
            font.bold: true
            color: workspace.appearanceColors.accent
        }
        Label {
            objectName: "filesColumnSize"
            visible: root.showSize
            Layout.preferredWidth: root.sizeColumnWidth
            Layout.minimumWidth: root.sizeColumnWidth
            Layout.maximumWidth: root.sizeColumnWidth
            horizontalAlignment: Text.AlignRight
            text: workspace.uiText["files.size"]
            font.bold: true
            color: workspace.appearanceColors.accent
        }
        Label {
            objectName: "filesColumnKind"
            visible: root.showKind
            Layout.preferredWidth: root.kindColumnWidth
            Layout.minimumWidth: root.kindColumnWidth
            Layout.maximumWidth: root.kindColumnWidth
            text: workspace.uiText["files.kind"]
            font.bold: true
            color: workspace.appearanceColors.accent
        }
        Item { Layout.preferredWidth: 32 }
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
        model: root.files ? root.files.treeEntries : []
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: entry
            required property int index
            required property var modelData
            readonly property bool actionable: modelData.type === "directory" || modelData.type === "file"
            objectName: "filesEntry_" + index
            width: ListView.view.width
            height: root.width < 600 ? 44 : 36
            activeFocusOnTab: actionable
            Accessible.role: actionable ? Accessible.Button : Accessible.StaticText
            Accessible.name: actionable
                ? (modelData.type === "directory" ? (modelData.expanded ? workspace.uiText["action.close"] : workspace.uiText["action.open"])
                    : workspace.uiText["files.preview"]) + " " + modelData.name
                : modelData.name
            function activate() {
                if (!root.files || root.files.busy) return
                root.files.activate(modelData.path)
            }
            TapHandler {
                enabled: entry.actionable && root.files && !root.files.busy
                onTapped: { entry.forceActiveFocus(); entry.activate() }
            }
            HoverHandler {
                id: entryHover
                enabled: entry.actionable
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                cursorShape: entry.actionable ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                    entry.activate(); event.accepted = true
                } else if (entry.modelData.type === "directory"
                           && ((event.key === Qt.Key_Right && !entry.modelData.expanded)
                               || (event.key === Qt.Key_Left && entry.modelData.expanded))) {
                    entry.activate(); event.accepted = true
                }
            }
            Rectangle {
                anchors.fill: parent
                color: entry.modelData.path === root.files.directory ? workspace.appearanceColors.selection
                    : entryHover.hovered ? workspace.appearanceColors.raised
                    : entry.index % 2 ? workspace.appearanceColors.inset : "transparent"
                border.width: entry.activeFocus ? 1 : 0
                border.color: workspace.appearanceColors.accent
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 10
                Item { Layout.preferredWidth: Math.min(entry.modelData.depth, 20) * 16; Layout.preferredHeight: 1 }
                KindGlyph {
                    Layout.preferredWidth: 12
                    Layout.preferredHeight: 12
                    visible: entry.modelData.type === "directory"
                    kind: entry.modelData.expanded ? "Expand" : "Next"
                    fill: workspace.appearanceColors.inset
                    stroke: workspace.appearanceColors.muted
                }
                Item { Layout.preferredWidth: 12; Layout.preferredHeight: 1; visible: entry.modelData.type !== "directory" }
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
                SelectableText {
                    objectName: "filesModified_" + entry.index
                    visible: root.showModified
                    Layout.preferredWidth: root.modifiedColumnWidth
                    Layout.minimumWidth: root.modifiedColumnWidth
                    Layout.maximumWidth: root.modifiedColumnWidth
                    text: entry.modelData.modified === undefined ? ""
                        : Qt.formatDateTime(new Date(Number(entry.modelData.modified) * 1000), Qt.DefaultLocaleShortDate)
                    wrapMode: TextEdit.NoWrap
                    clip: true
                    color: workspace.appearanceColors.muted
                }
                SelectableText {
                    objectName: "filesSize_" + entry.index
                    visible: root.showSize
                    Layout.preferredWidth: root.sizeColumnWidth
                    Layout.minimumWidth: root.sizeColumnWidth
                    Layout.maximumWidth: root.sizeColumnWidth
                    horizontalAlignment: TextEdit.AlignRight
                    text: entry.modelData.type === "file" ? root.fileSize(entry.modelData.size) : ""
                    wrapMode: TextEdit.NoWrap
                    clip: true
                    color: workspace.appearanceColors.muted
                }
                Label {
                    visible: root.showKind
                    Layout.preferredWidth: root.kindColumnWidth
                    Layout.minimumWidth: root.kindColumnWidth
                    Layout.maximumWidth: root.kindColumnWidth
                    text: workspace.uiText[entry.modelData.type === "directory" ? "files.folder"
                        : entry.modelData.type === "file" ? "files.file"
                        : entry.modelData.type === "link" ? "files.link" : "files.other"]
                    color: workspace.appearanceColors.muted
                }
                IconButton {
                    objectName: "filesDownload_" + entry.index
                    Layout.preferredWidth: 32
                    visible: entry.actionable
                    glyph: "Download"
                    text: workspace.uiText["files.download"] + " " + entry.modelData.name
                    enabled: root.files && !root.files.busy
                    onClicked: if (entry.modelData.type === "directory") root.files.downloadFolder(entry.modelData.path)
                        else root.files.downloadPath(entry.modelData.path)
                }
                Item { Layout.preferredWidth: 32; visible: !entry.actionable }
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 180
        visible: root.files && root.files.previewName !== ""
        spacing: 8
        ScrollView {
            id: previewScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            SelectableText {
                objectName: root.files && root.files.editing ? "filesEditor" : "filesPreviewText"
                width: previewScroll.availableWidth
                height: Math.max(previewScroll.availableHeight, contentHeight)
                readOnly: !root.files || !root.files.editing
                text: root.files ? root.files.editing ? root.files.draftText : root.files.previewText : ""
                wrapMode: TextEdit.WrapAnywhere
                color: workspace.appearanceColors.text
                font.family: "monospace"
                Accessible.name: root.files ? root.files.previewName : ""
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                onTextChanged: if (root.files && root.files.editing) root.files.setDraftText(text)
                Keys.onPressed: function(event) {
                    if (root.files && root.files.editing && event.matches(StandardKey.Save)) {
                        if (root.files) root.files.saveEdit()
                        event.accepted = true
                    }
                }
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
