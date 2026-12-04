import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: radar
    objectName: "technologyRadar"
    property string category: "images"
    property string searchText: ""
    property string selectedKey: ""
    readonly property var items: category === "images" ? workspace.technologyImages : workspace.technologyApis
    readonly property var matches: searchText === "" ? items : items.filter(item => (item.name + " " + item.source + " "
        + item.versions.map(version => version.version + " " + version.image).join(" ")).toLocaleLowerCase().includes(searchText.toLocaleLowerCase()))
    readonly property var chartItems: matches.slice(0, width < 600 ? 16 : 32)
    readonly property var selected: items.find(item => item.key === selectedKey) || ({})
    onCategoryChanged: { search.text = ""; selectedKey = "" }
    function openItem(item) { selectedKey = item.key; detail.open() }
    padding: 12
    background: Rectangle { color: workspace.appearanceColors.panel }
    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Label { text: workspace.uiText["tech.title"]; font.bold: true; color: workspace.appearanceColors.text }
            Item { Layout.fillWidth: true }
            Label {
                objectName: "technologyCount"
                text: radar.items.length + " " + (radar.category === "images" ? workspace.uiText["tech.images"] : workspace.uiText["tech.apiKinds"])
                color: workspace.appearanceColors.muted
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            FlatButton {
                objectName: "technologyImages"
                text: workspace.uiText["tech.images"]
                checkable: true; checked: radar.category === "images"
                onClicked: radar.category = "images"
            }
            FlatButton {
                objectName: "technologyApis"
                text: workspace.uiText["tech.apiKinds"]
                checkable: true; checked: radar.category === "apis"
                onClicked: radar.category = "apis"
            }
            Item { Layout.fillWidth: radar.width >= 720 }
            TextField {
                id: search
                objectName: "technologySearch"
                Layout.fillWidth: radar.width < 720
                Layout.preferredWidth: radar.width >= 720 ? 320 : 100
                Layout.minimumWidth: 80
                placeholderText: workspace.uiText["tech.search"]
                Accessible.name: placeholderText
                onTextChanged: radar.searchText = text
            }
        }
        SplitView {
            Layout.fillWidth: true; Layout.fillHeight: true
            orientation: radar.width >= 720 ? Qt.Horizontal : Qt.Vertical
            Item {
                id: chart
                objectName: "technologyChart"
                SplitView.fillWidth: true
                SplitView.fillHeight: radar.width >= 720
                SplitView.preferredHeight: radar.width >= 720 ? radar.height : Math.min(350, Math.max(220, radar.width - 24))
                SplitView.minimumHeight: 180
                SplitView.minimumWidth: 220
                Label {
                    anchors.left: parent.left; anchors.top: parent.top
                    text: radar.category === "images" ? workspace.uiText["tech.podFrequency"] : workspace.uiText["tech.resourceFrequency"]
                    color: workspace.appearanceColors.muted
                    font.pixelSize: workspace.textSizes.caption
                }
                Item {
                    id: plot
                    anchors.fill: parent
                    anchors.topMargin: 24
                    readonly property real diameter: Math.max(80, Math.min(width, height,
                        radar.chartItems.length < 4 ? 400 : radar.chartItems.length < 16 ? 560 : 720) - 24)
                    readonly property int most: radar.chartItems.length ? radar.chartItems[0].count : 0
                    readonly property int least: radar.chartItems.length ? radar.chartItems[radar.chartItems.length - 1].count : 0
                    Canvas {
                        id: rings
                        anchors.fill: parent
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const painter = getContext("2d")
                            painter.clearRect(0, 0, width, height)
                            painter.strokeStyle = workspace.appearanceColors.border
                            painter.lineWidth = 1
                            for (const fraction of [0.18, 0.31, 0.43]) {
                                painter.beginPath()
                                painter.arc(width / 2, height / 2, plot.diameter * fraction, 0, Math.PI * 2)
                                painter.stroke()
                            }
                        }
                    }
                    Connections {
                        target: plot
                        function onDiameterChanged() { rings.requestPaint() }
                    }
                    Connections {
                        target: workspace
                        function onAppearanceChanged() { rings.requestPaint() }
                    }
                    Label {
                        anchors.centerIn: parent
                        width: 70
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: workspace.uiText["tech.mostUsed"]
                        color: workspace.appearanceColors.muted
                        font.pixelSize: workspace.textSizes.caption
                    }
                    Repeater {
                        model: radar.chartItems
                        delegate: Button {
                            id: marker
                            required property int index
                            required property var modelData
                            readonly property real angle: -Math.PI / 2 + index * 2.399963229728653
                            readonly property real frequency: radar.chartItems.length === 1 ? 1 : plot.most === plot.least ? 0
                                : (Math.log(modelData.count) - Math.log(plot.least)) / (Math.log(plot.most) - Math.log(plot.least))
                            readonly property real distance: plot.diameter * (0.43 - 0.25 * frequency)
                            objectName: "technologyMarker_" + index
                            width: 34; height: 34
                            x: plot.width / 2 + Math.cos(angle) * distance - width / 2
                            y: plot.height / 2 + Math.sin(angle) * distance - height / 2
                            text: String(index + 1)
                            Accessible.name: modelData.name + ", " + modelData.count + " "
                                + (radar.category === "images" ? workspace.uiText["tech.pods"] : workspace.uiText["tech.resources"])
                            onClicked: radar.openItem(modelData)
                            background: Rectangle {
                                radius: width / 2
                                color: marker.down ? workspace.appearanceColors.selection : workspace.appearanceColors.raised
                                border.width: 1
                                border.color: marker.activeFocus ? workspace.appearanceColors.accent : workspace.appearanceColors.border
                            }
                            contentItem: Label {
                                text: marker.text
                                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                                color: workspace.appearanceColors.text
                            }
                            Label {
                                anchors.top: parent.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 110
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                visible: radar.chartItems.length <= 8
                                text: marker.modelData.name
                                color: workspace.appearanceColors.text
                                font.pixelSize: workspace.textSizes.caption
                            }
                        }
                    }
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom
                    text: radar.matches.length > radar.chartItems.length
                        ? workspace.uiText["tech.topShown"].replace("{0}", radar.chartItems.length).replace("{1}", radar.matches.length) : ""
                    color: workspace.appearanceColors.muted
                    font.pixelSize: workspace.textSizes.caption
                }
            }
            ListView {
                id: inventoryList
                objectName: "technologyList"
                SplitView.fillWidth: radar.width < 720
                SplitView.fillHeight: true
                SplitView.preferredWidth: radar.width >= 720 ? Math.min(400, radar.width * 0.4) : radar.width
                SplitView.minimumWidth: 220
                SplitView.minimumHeight: 130
                clip: true
                model: radar.matches
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: FlatButton {
                    required property int index
                    required property var modelData
                    objectName: "technologyRow_" + index
                    width: inventoryList.width
                    text: modelData.name
                    Accessible.name: (index + 1) + ". " + modelData.source + ", " + modelData.count + " "
                        + (radar.category === "images" ? workspace.uiText["tech.pods"] : workspace.uiText["tech.resources"])
                    onClicked: radar.openItem(modelData)
                    background: Rectangle {
                        color: parent.down ? workspace.appearanceColors.selection
                            : parent.hovered ? workspace.appearanceColors.raised : "transparent"
                        border.width: parent.activeFocus ? 1 : 0
                        border.color: workspace.appearanceColors.accent
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        Label { text: String(index + 1); color: workspace.appearanceColors.muted; Layout.preferredWidth: 28 }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.minimumWidth: 0
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                text: modelData.name
                                elide: Text.ElideRight
                                color: workspace.appearanceColors.text
                            }
                            Label {
                                Layout.fillWidth: true
                                text: modelData.source + "  ·  " + modelData.versions.map(version => version.version || workspace.uiText["tech.noTag"]).join(", ")
                                elide: Text.ElideRight
                                color: workspace.appearanceColors.muted
                                font.pixelSize: workspace.textSizes.caption
                            }
                        }
                        Label { text: String(modelData.count); color: workspace.appearanceColors.accent }
                    }
                }
                Label {
                    objectName: "technologyEmpty"
                    anchors.centerIn: parent
                    width: Math.max(0, parent.width - 24)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    visible: inventoryList.count === 0
                    text: !workspace.technologyReady ? workspace.uiText["tech.indexing"]
                        : radar.searchText !== "" ? workspace.uiText["tech.noMatch"] : workspace.uiText["tech.empty"]
                    color: workspace.appearanceColors.muted
                }
            }
        }
    }
    Dialog {
        id: detail
        objectName: "technologyDetail"
        parent: Overlay.overlay
        modal: true
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 720)
        height: Math.min(parent.height - 24, 620)
        padding: 14
        title: radar.selected.name || workspace.uiText["tech.title"]
        background: Rectangle {
            radius: workspace.appearanceColors.controlRadius
            color: workspace.appearanceColors.panel
            border.color: workspace.appearanceColors.border
        }
        header: RowLayout {
            Label { Layout.fillWidth: true; Layout.leftMargin: 14; text: detail.title; font.bold: true; color: workspace.appearanceColors.text; elide: Text.ElideRight }
            IconButton { objectName: "technologyDetailClose"; glyph: "Close"; text: workspace.uiText["action.close"]; onClicked: detail.close() }
        }
        contentItem: ColumnLayout {
            spacing: 8
            Label { Layout.fillWidth: true; text: radar.selected.source || ""; color: workspace.appearanceColors.muted; elide: Text.ElideMiddle }
            Label {
                text: (radar.selected.count || 0) + " " + (radar.category === "images" ? workspace.uiText["tech.pods"] : workspace.uiText["tech.resources"])
                color: workspace.appearanceColors.accent
            }
            Label { text: radar.category === "images" ? workspace.uiText["tech.tags"] : workspace.uiText["tech.apiVersions"]; font.bold: true; color: workspace.appearanceColors.text }
            ListView {
                objectName: "technologyVersions"
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(130, Math.max(36, contentHeight))
                clip: true
                model: radar.selected.versions || []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: Label {
                    required property var modelData
                    width: ListView.view.width
                    text: (modelData.version || workspace.uiText["tech.noTag"]) + "  ·  " + modelData.count
                        + (modelData.image ? "  ·  " + modelData.image : "")
                    elide: Text.ElideMiddle
                    color: workspace.appearanceColors.text
                    Accessible.name: text
                }
            }
            Label { text: workspace.uiText["tech.resources"]; font.bold: true; color: workspace.appearanceColors.text }
            ListView {
                id: referenceList
                objectName: "technologyResources"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                model: detail.visible ? workspace.technologyResources(radar.category, radar.selectedKey) : []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: FlatButton {
                    required property var modelData
                    required property int index
                    objectName: "technologyResource_" + index
                    width: referenceList.width
                    text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                    Accessible.name: text
                    onClicked: { workspace.inspectPath(modelData.path); detail.close() }
                }
            }
        }
    }
}
