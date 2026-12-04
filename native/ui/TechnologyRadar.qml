import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Podlord.Graphics 1.0

Pane {
    id: radar
    objectName: "technologyRadar"
    property string category: "images"
    property string searchText: ""
    property string selectedKey: ""
    property string selectedCategory: "images"
    readonly property var items: category === "images" ? workspace.technologyImages : workspace.technologyApis
    readonly property var matches: searchText === "" ? items : items.filter(item => (item.name + " " + item.source + " "
        + item.versions.map(version => version.version + " " + version.image).join(" ")).toLocaleLowerCase().includes(searchText.toLocaleLowerCase()))
    readonly property var selected: (selectedCategory === "kubelet" ? workspace.technologyKubeletVersions
        : selectedCategory === "images" ? workspace.technologyImages : workspace.technologyApis)
        .find(item => item.key === selectedKey) || ({})
    function titleFor(item) {
        const variants = item.versions || []
        const tagged = variants.filter(value => value.version && !value.version.startsWith("sha256:"))
            .sort((left, right) => right.count - left.count)
        const versions = tagged.map(value => value.version).filter((value, index, all) => all.indexOf(value) === index)
        const shown = versions.slice(0, 2).join(", ")
        const version = shown + (versions.length > 2 ? " +" + (versions.length - 2) : "")
        return item.name + (version ? " " + version : "") + " (" + item.count + ")"
    }
    onCategoryChanged: { search.text = ""; selectedKey = "" }
    function openItem(item, group) { selectedCategory = group || category; selectedKey = item.key; detail.open() }
    padding: 12
    background: Rectangle { color: workspace.appearanceColors.panel }
    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Label { text: workspace.uiText["tech.title"]; font.bold: true; color: workspace.appearanceColors.text }
            Item { Layout.fillWidth: true }
            SelectableText {
                objectName: "technologyCount"
                text: radar.items.length + " " + (radar.category === "images" ? workspace.uiText["tech.images"]
                    : radar.category === "apis" ? workspace.uiText["tech.apiKinds"] : workspace.uiText["tech.kubeletVersions"])
                color: workspace.appearanceColors.muted
                wrapMode: TextEdit.NoWrap
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: radar.width >= 720 ? 4 : 3
            rowSpacing: 6
            columnSpacing: 6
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
            Item { Layout.fillWidth: true }
            TextField {
                id: search
                objectName: "technologySearch"
                Layout.fillWidth: true
                Layout.columnSpan: radar.width >= 720 ? 1 : 3
                Layout.preferredWidth: radar.width >= 720 ? 320 : radar.width - 24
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
                Row {
                    id: zoomControls
                    anchors.right: parent.right; anchors.top: parent.top
                    spacing: 4
                    IconButton { objectName: "technologyZoomOut"; glyph: "ZoomOut"; text: "Zoom out"; onClicked: chartViewport.zoomBy(1 / 1.18, chartViewport.width / 2, chartViewport.height / 2) }
                    IconButton { objectName: "technologyZoomIn"; glyph: "ZoomIn"; text: "Zoom in"; onClicked: chartViewport.zoomBy(1.18, chartViewport.width / 2, chartViewport.height / 2) }
                }
                Row {
                    id: kubeletVersions
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: zoomControls.height + 4
                    spacing: 4
                    visible: radar.category === "images"
                    Repeater {
                        model: workspace.technologyKubeletVersions
                        delegate: FlatButton {
                            required property int index
                            required property var modelData
                            objectName: index === 0 ? "technologyKubelet" : "technologyKubelet_" + index
                            text: radar.titleFor(modelData)
                            Accessible.name: text + ", " + workspace.uiText["tech.nodes"]
                            onClicked: radar.openItem(modelData, "kubelet")
                        }
                    }
                }
                RadarWater {
                    anchors.fill: chartViewport
                    z: -1
                    color: "#061621"
                    viewPose: ({x: -chartViewport.contentX / chartViewport.zoom,
                        y: -chartViewport.contentY / chartViewport.zoom, zoom: chartViewport.zoom})
                    speedPercent: workspace.radarWaterEnabled ? workspace.radarWaterSpeedPercent : 0
                    playing: radar.visible && speedPercent > 0 && !workspace.alerts.reducedMotion
                }
                Flickable {
                    id: chartViewport
                    objectName: "technologyViewport"
                    anchors.fill: parent
                    anchors.topMargin: zoomControls.height + 8 + (kubeletVersions.visible ? kubeletVersions.height + 4 : 0)
                    clip: true
                    contentWidth: plot.width
                    contentHeight: plot.height
                    boundsBehavior: Flickable.StopAtBounds
                    property real zoom: 1
                    function zoomBy(factor, x, y) {
                        const next = Math.max(0.65, Math.min(3, zoom * factor))
                        if (next === zoom) return
                        const previousWidth = plot.width
                        const previousHeight = plot.height
                        const fractionX = (contentX + x) / previousWidth
                        const fractionY = (contentY + y) / previousHeight
                        zoom = next
                        contentX = Math.max(0, Math.min(contentWidth - width, fractionX * plot.width - x))
                        contentY = Math.max(0, Math.min(contentHeight - height, fractionY * plot.height - y))
                    }
                    WheelHandler {
                        target: null
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        onWheel: function(event) {
                            chartViewport.zoomBy(Math.pow(1.18, (event.pixelDelta.y || event.angleDelta.y) / 120), event.x, event.y)
                            event.accepted = true
                        }
                    }
                Item {
                    id: plot
                    readonly property real extent: (160 + Math.max(Math.sqrt(radar.matches.length) * 170,
                        radar.matches.length * 47)) * chartViewport.zoom
                    width: Math.max(chartViewport.width, extent)
                    height: Math.max(chartViewport.height, extent)
                    readonly property real diameter: Math.max(80, Math.min(width, height) - 24 * chartViewport.zoom)
                    readonly property int most: radar.matches.length ? radar.matches[0].count : 0
                    readonly property int least: radar.matches.length ? radar.matches[radar.matches.length - 1].count : 0
                    Repeater {
                        model: radar.matches.length ? 3 : 0
                        delegate: Rectangle {
                            required property int index
                            objectName: "technologyRing_" + index
                            readonly property var item: radar.matches.length
                                ? radar.matches[index === 0 ? radar.matches.length - 1
                                    : index === 1 ? Math.floor((radar.matches.length - 1) / 2) : 0] : ({})
                            readonly property color ringColor: item.key
                                ? workspace.resourceIdentityColor(radar.category === "images" ? item.key : item.name)
                                : workspace.appearanceColors.border
                            width: plot.diameter * [0.86, 0.62, 0.36][index]
                            height: width
                            anchors.centerIn: parent
                            radius: width / 2
                            color: Qt.rgba(ringColor.r, ringColor.g, ringColor.b, 0.22)
                            border.width: 1
                            border.color: ringColor
                        }
                    }
                    Repeater {
                        model: radar.matches
                        delegate: Button {
                            id: marker
                            required property int index
                            required property var modelData
                            readonly property string resourceKind: radar.category === "images" ? "Pod" : modelData.name
                            readonly property color resourceColor: workspace.resourceIdentityColor(
                                radar.category === "images" ? modelData.key : resourceKind)
                            readonly property real angle: -Math.PI / 2 + index * 2.399963229728653
                            readonly property real frequency: radar.matches.length === 1 ? 1 : plot.most === plot.least ? 0
                                : (Math.log(modelData.count) - Math.log(plot.least)) / (Math.log(plot.most) - Math.log(plot.least))
                            readonly property real distance: plot.diameter * (0.43 - 0.25 * frequency)
                            objectName: "technologyMarker_" + index
                            width: 30 * chartViewport.zoom; height: width
                            x: plot.width / 2 + Math.cos(angle) * distance - width / 2
                            y: plot.height / 2 + Math.sin(angle) * distance - height / 2
                            text: String(modelData.count)
                            Accessible.name: radar.titleFor(modelData)
                            onClicked: radar.openItem(modelData)
                            background: Rectangle {
                                radius: 4 * chartViewport.zoom
                                color: marker.down || radar.selectedKey === marker.modelData.key
                                    ? workspace.appearanceColors.selection : workspace.appearanceColors.raised
                                border.width: marker.activeFocus ? 2 : 1
                                border.color: marker.resourceColor
                            }
                            contentItem: KindGlyph {
                                kind: marker.resourceKind
                                fill: workspace.appearanceColors.inset
                                stroke: marker.resourceColor
                                Accessible.ignored: true
                            }
                            SelectableText {
                                objectName: "technologyMarkerLabel_" + marker.index
                                anchors.verticalCenter: parent.verticalCenter
                                x: Math.cos(marker.angle) >= 0 ? parent.width + 5 * chartViewport.zoom
                                    : -width - 5 * chartViewport.zoom
                                width: 150 * chartViewport.zoom
                                height: 40 * chartViewport.zoom
                                horizontalAlignment: Math.cos(marker.angle) >= 0 ? Text.AlignLeft : Text.AlignRight
                                wrapMode: TextEdit.Wrap
                                text: radar.titleFor(marker.modelData)
                                color: marker.resourceColor
                                font.pixelSize: workspace.textSizes.caption * chartViewport.zoom
                            }
                        }
                    }
                }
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
                    text: radar.titleFor(modelData)
                    Accessible.name: (index + 1) + ". " + text + ", " + modelData.source
                    onClicked: radar.openItem(modelData)
                    background: Rectangle {
                        color: parent.down ? workspace.appearanceColors.selection
                            : parent.hovered ? workspace.appearanceColors.raised : "transparent"
                        border.width: parent.activeFocus ? 1 : 0
                        border.color: workspace.appearanceColors.accent
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        KindGlyph {
                            Layout.preferredWidth: 20; Layout.preferredHeight: 20
                            kind: radar.category === "images" ? "Pod" : modelData.name
                            fill: workspace.appearanceColors.inset
                            stroke: workspace.resourceIdentityColor(radar.category === "images" ? modelData.key : kind)
                            Accessible.ignored: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.minimumWidth: 0
                            spacing: 0
                            SelectableText {
                                Layout.fillWidth: true
                                text: radar.titleFor(modelData)
                                wrapMode: TextEdit.NoWrap
                                horizontalAlignment: Text.AlignLeft
                                clip: true
                                color: workspace.resourceIdentityColor(radar.category === "images" ? modelData.key : modelData.name)
                            }
                            SelectableText {
                                Layout.fillWidth: true
                                text: modelData.source + "  ·  " + modelData.versions.map(version => version.version || workspace.uiText["tech.noTag"])
                                    .filter((value, index, all) => all.indexOf(value) === index).join(", ")
                                wrapMode: TextEdit.NoWrap
                                horizontalAlignment: Text.AlignLeft
                                clip: true
                                color: workspace.appearanceColors.muted
                                font.pixelSize: workspace.textSizes.caption
                            }
                        }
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
        title: radar.selected.key ? radar.titleFor(radar.selected) : workspace.uiText["tech.title"]
        background: Rectangle {
            radius: workspace.appearanceColors.controlRadius
            color: workspace.appearanceColors.panel
            border.color: workspace.appearanceColors.border
        }
        header: RowLayout {
            SelectableText { Layout.fillWidth: true; Layout.leftMargin: 14; text: detail.title; font.bold: true; color: workspace.appearanceColors.text; wrapMode: TextEdit.NoWrap; clip: true }
            IconButton { objectName: "technologyDetailClose"; glyph: "Close"; text: workspace.uiText["action.close"]; onClicked: detail.close() }
        }
        contentItem: ColumnLayout {
            spacing: 8
            SelectableText { Layout.fillWidth: true; text: radar.selected.source || ""; color: workspace.appearanceColors.muted; wrapMode: TextEdit.NoWrap; clip: true }
            SelectableText {
                text: (radar.selected.count || 0) + " " + (radar.selectedCategory === "images" ? workspace.uiText["tech.pods"]
                    : radar.selectedCategory === "apis" ? workspace.uiText["tech.resources"] : workspace.uiText["tech.nodes"])
                color: workspace.appearanceColors.accent
                wrapMode: TextEdit.NoWrap
            }
            Label { text: radar.selectedCategory === "images" ? workspace.uiText["tech.tags"] : radar.selectedCategory === "apis" ? workspace.uiText["tech.apiVersions"] : workspace.uiText["tech.kubeletVersions"]; font.bold: true; color: workspace.appearanceColors.text }
            ListView {
                objectName: "technologyVersions"
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(130, Math.max(36, contentHeight))
                clip: true
                model: radar.selected.versions || []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: SelectableText {
                    required property var modelData
                    width: ListView.view.width
                    text: (modelData.version || workspace.uiText["tech.noTag"]) + "  ·  " + modelData.count
                        + (modelData.image ? "  ·  " + modelData.image : "")
                    wrapMode: TextEdit.NoWrap
                    clip: true
                    color: workspace.appearanceColors.text
                }
            }
            Label { text: workspace.uiText["tech.resources"]; font.bold: true; color: workspace.appearanceColors.text }
            ListView {
                id: referenceList
                objectName: "technologyResources"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                model: detail.visible ? workspace.technologyResources(radar.selectedCategory, radar.selectedKey) : []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: FlatButton {
                    id: referenceButton
                    required property var modelData
                    required property int index
                    objectName: "technologyResourceOpen_" + index
                    width: referenceList.width
                    text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                    function inspect() { workspace.inspectPath(modelData.path); detail.close() }
                    onClicked: inspect()
                    contentItem: RowLayout {
                        spacing: 8
                        KindGlyph {
                            Layout.preferredWidth: 18; Layout.preferredHeight: 18
                            kind: modelData.kind
                            fill: workspace.appearanceColors.inset
                            stroke: workspace.resourceIdentityColor(kind)
                            Accessible.ignored: true
                        }
                        SelectableText {
                            objectName: "technologyResourceText_" + index
                            Layout.fillWidth: true
                            text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                            color: workspace.resourceIdentityColor(modelData.kind)
                            wrapMode: TextEdit.NoWrap
                            clip: true
                            TapHandler { onTapped: referenceButton.inspect() }
                        }
                    }
                }
            }
            FlatButton {
                objectName: "technologyShowMap"
                Layout.alignment: Qt.AlignRight
                text: workspace.uiText["tech.showOnMap"]
                enabled: !!radar.selected.key
                onClicked: if (workspace.showTechnologyOnMap(radar.selectedCategory, radar.selectedKey, radar.titleFor(radar.selected))) detail.close()
            }
        }
    }
}
