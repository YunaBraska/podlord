import QtQuick
import QtQuick.Controls

Item {
    id: matrix
    objectName: "technologyMatrix"
    property var rows: []
    property var columns: []
    property string category: "software"
    property string searchText: ""
    property string selectedKey: ""
    readonly property int contextWidth: Math.max(180, Math.min(230, width * 0.25))
    readonly property int cellWidth: 188
    readonly property int rowHeight: 48
    signal cellActivated(var session, var column, var cell)

    function focusColumn(key) {
        const index = columns.findIndex(column => column.key === key)
        if (index >= 0) horizontal.contentX = Math.max(0, Math.min(horizontal.contentWidth - horizontal.width,
            contextWidth + index * cellWidth - horizontal.width / 2 + cellWidth / 2))
    }
    function statusColor(severity) {
        return severity > 1 ? workspace.appearanceColors.danger
            : severity > 0 ? workspace.appearanceColors.warning : workspace.appearanceColors.success
    }
    function stateText(state) {
        return state === "auth" ? workspace.uiText["tech.signIn"]
            : state === "unavailable" ? workspace.uiText["tech.unavailable"]
            : workspace.uiText["tech.loading"]
    }

    Flickable {
        id: horizontal
        anchors.fill: parent
        clip: true
        contentWidth: matrix.contextWidth + matrix.columns.length * matrix.cellWidth
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.horizontal: ScrollBar {}
        Column {
            width: horizontal.contentWidth
            height: horizontal.height
            spacing: 0
            Row {
                height: 44
                Rectangle {
                    width: matrix.contextWidth; height: parent.height
                    color: workspace.appearanceColors.panel
                    border.color: workspace.appearanceColors.border
                    SelectableText {
                        anchors.fill: parent; anchors.margins: 10
                        verticalAlignment: Text.AlignVCenter
                        text: workspace.uiText["tech.loadedContexts"]
                        color: workspace.appearanceColors.accent
                        font.bold: true
                    }
                }
                Repeater {
                    model: matrix.columns
                    delegate: Rectangle {
                        required property var modelData
                        width: matrix.cellWidth; height: 44
                        color: matrix.selectedKey === modelData.key ? workspace.appearanceColors.selection
                            : workspace.appearanceColors.panel
                        border.color: workspace.appearanceColors.border
                        SelectableText {
                            anchors.fill: parent; anchors.margins: 8
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.name
                            color: workspace.appearanceColors.text
                            font.bold: true
                            wrapMode: TextEdit.NoWrap
                            clip: true
                        }
                    }
                }
            }
            ListView {
                id: contextList
                objectName: "technologyMatrixRows"
                width: parent.width
                height: Math.max(0, parent.height - 44)
                clip: true
                model: matrix.rows
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: Row {
                    required property var modelData
                    required property int index
                    readonly property var cells: modelData[matrix.category] || ({})
                    width: contextList.width
                    height: matrix.rowHeight
                    Rectangle {
                        width: matrix.contextWidth; height: matrix.rowHeight
                        color: index % 2 ? workspace.appearanceColors.panel : workspace.appearanceColors.inset
                        border.color: workspace.appearanceColors.border
                        SelectableText {
                            x: 8; y: modelData.loaded ? 12 : 4
                            width: parent.width - 16; height: 20
                            text: modelData.name
                            color: workspace.appearanceColors.text
                            wrapMode: TextEdit.NoWrap
                            clip: true
                        }
                        SelectableText {
                            x: 8; y: 25
                            width: parent.width - 16; height: 18
                            visible: !modelData.loaded
                            text: matrix.stateText(modelData.state)
                            color: workspace.appearanceColors.warning
                            font.pixelSize: workspace.textSizes.caption
                        }
                    }
                    Repeater {
                        model: matrix.columns
                        delegate: FlatButton {
                            id: cellButton
                            required property var modelData
                            readonly property var cell: cells[modelData.key] || ({})
                            readonly property bool present: cell.count > 0
                            objectName: "technologyMatrixCell_" + index + "_" + modelData.key
                            width: matrix.cellWidth; height: matrix.rowHeight
                            enabled: present
                            text: present ? (cell.versions.length ? cell.versions.join(", ") : workspace.uiText["tech.noTag"])
                                + "  (" + cell.count + ")"
                                : parent.modelData.loaded ? "-" : matrix.stateText(parent.modelData.state)
                            Accessible.name: modelData.name + ", " + text
                            onClicked: matrix.cellActivated(parent.modelData, modelData, cell)
                            background: Rectangle {
                                color: cellButton.down || cellButton.hovered ? workspace.appearanceColors.raised
                                    : index % 2 ? workspace.appearanceColors.panel : workspace.appearanceColors.inset
                                border.color: cellButton.present ? matrix.statusColor(cellButton.cell.severity)
                                    : workspace.appearanceColors.border
                                border.width: cellButton.present && matrix.selectedKey === cellButton.modelData.key ? 2 : 1
                            }
                            contentItem: SelectableText {
                                text: cellButton.text
                                color: cellButton.present ? matrix.statusColor(cellButton.cell.severity)
                                    : workspace.appearanceColors.muted
                                verticalAlignment: Text.AlignVCenter
                                leftPadding: 8; rightPadding: 8
                                wrapMode: TextEdit.NoWrap
                                clip: true
                                TapHandler { onTapped: matrix.cellActivated(cellButton.parent.modelData, cellButton.modelData, cellButton.cell) }
                                HoverHandler { cursorShape: cellButton.present ? Qt.PointingHandCursor : Qt.ArrowCursor }
                            }
                        }
                    }
                }
            }
        }
    }
    Label {
        anchors.centerIn: parent
        visible: matrix.rows.length === 0 || matrix.columns.length === 0
        text: matrix.rows.length === 0
            ? (workspace.tabs.length ? workspace.uiText["tech.indexing"] : workspace.uiText["tech.noOpenContexts"])
            : matrix.searchText !== "" ? workspace.uiText["tech.noMatch"] : workspace.uiText["tech.emptyMatrix"]
        color: workspace.appearanceColors.muted
    }
}
