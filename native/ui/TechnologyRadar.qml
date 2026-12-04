import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: radar
    objectName: "technologyRadar"
    property string category: "images"
    property string searchText: ""
    property string selectedKey: ""
    readonly property var items: category === "images" ? workspace.technologyImages
        : category === "apis" ? workspace.technologyApis : workspace.technologyKubeletVersions
    readonly property var matches: searchText === "" ? items : items.filter(item => (item.name + " " + item.source + " "
        + item.versions.map(version => version.version + " " + version.image).join(" ")).toLocaleLowerCase().includes(searchText.toLocaleLowerCase()))
    readonly property var selected: items.find(item => item.key === selectedKey) || ({})
    function titleFor(item) {
        const variants = item.versions || []
        const version = variants.length === 1 ? variants[0].version : ""
        return item.name + (version && !version.startsWith("sha256:") ? " " + version : "") + " (" + item.count + ")"
    }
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
            columns: radar.width >= 720 ? 5 : 3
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
            FlatButton {
                objectName: "technologyKubelet"
                text: workspace.uiText["tech.kubeletVersions"]
                checkable: true; checked: radar.category === "kubelet"
                onClicked: radar.category = "kubelet"
            }
            Item { visible: radar.width >= 720; Layout.fillWidth: true }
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
                Label {
                    anchors.left: parent.left; anchors.top: parent.top
                    width: Math.max(0, parent.width - zoomControls.width - 8)
                    text: radar.category === "images" ? workspace.uiText["tech.podFrequency"]
                        : radar.category === "apis" ? workspace.uiText["tech.resourceFrequency"] : workspace.uiText["tech.nodeFrequency"]
                    color: workspace.appearanceColors.muted
                    font.pixelSize: workspace.textSizes.caption
                    elide: Text.ElideRight
                }
                Row {
                    id: zoomControls
                    anchors.right: parent.right; anchors.top: parent.top
                    spacing: 4
                    IconButton { objectName: "technologyZoomOut"; glyph: "ZoomOut"; text: "Zoom out"; onClicked: chartViewport.zoomBy(1 / 1.18, chartViewport.width / 2, chartViewport.height / 2) }
                    IconButton { objectName: "technologyZoomIn"; glyph: "ZoomIn"; text: "Zoom in"; onClicked: chartViewport.zoomBy(1.18, chartViewport.width / 2, chartViewport.height / 2) }
                }
                Flickable {
                    id: chartViewport
                    objectName: "technologyViewport"
                    anchors.fill: parent
                    anchors.topMargin: 40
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
                    width: Math.max(chartViewport.width, (160 + Math.sqrt(radar.matches.length) * 170) * chartViewport.zoom)
                    height: Math.max(chartViewport.height, (160 + Math.sqrt(radar.matches.length) * 170) * chartViewport.zoom)
                    readonly property real diameter: Math.max(80, Math.min(width, height) - 24)
                    readonly property int most: radar.matches.length ? radar.matches[0].count : 0
                    readonly property int least: radar.matches.length ? radar.matches[radar.matches.length - 1].count : 0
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
                        model: radar.matches
                        delegate: Button {
                            id: marker
                            required property int index
                            required property var modelData
                            readonly property real angle: -Math.PI / 2 + index * 2.399963229728653
                            readonly property real frequency: radar.matches.length === 1 ? 1 : plot.most === plot.least ? 0
                                : (Math.log(modelData.count) - Math.log(plot.least)) / (Math.log(plot.most) - Math.log(plot.least))
                            readonly property real distance: plot.diameter * (0.43 - 0.25 * frequency)
                            objectName: "technologyMarker_" + index
                            width: 34; height: 34
                            x: plot.width / 2 + Math.cos(angle) * distance - width / 2
                            y: plot.height / 2 + Math.sin(angle) * distance - height / 2
                            text: String(index + 1)
                            Accessible.name: radar.titleFor(modelData)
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
                                objectName: "technologyMarkerLabel_" + marker.index
                                anchors.verticalCenter: parent.verticalCenter
                                x: Math.cos(marker.angle) >= 0 ? parent.width + 5 : -width - 5
                                width: 140
                                horizontalAlignment: Math.cos(marker.angle) >= 0 ? Text.AlignLeft : Text.AlignRight
                                elide: Text.ElideRight
                                visible: radar.matches.length <= 8 || marker.hovered || marker.activeFocus
                                    || radar.selectedKey === marker.modelData.key
                                text: radar.titleFor(marker.modelData)
                                color: workspace.appearanceColors.text
                                font.pixelSize: workspace.textSizes.caption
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
                        Label { text: String(index + 1); color: workspace.appearanceColors.muted; Layout.preferredWidth: 28 }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.minimumWidth: 0
                            spacing: 0
                            SelectableText {
                                Layout.fillWidth: true
                                text: radar.titleFor(modelData)
                                wrapMode: TextEdit.NoWrap
                                horizontalAlignment: Text.AlignLeft
                                clip: true
                                color: workspace.appearanceColors.text
                            }
                            SelectableText {
                                Layout.fillWidth: true
                                text: modelData.source + "  ·  " + modelData.versions.map(version => version.version || workspace.uiText["tech.noTag"]).join(", ")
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
                text: (radar.selected.count || 0) + " " + (radar.category === "images" ? workspace.uiText["tech.pods"]
                    : radar.category === "apis" ? workspace.uiText["tech.resources"] : workspace.uiText["tech.nodes"])
                color: workspace.appearanceColors.accent
                wrapMode: TextEdit.NoWrap
            }
            Label { text: radar.category === "images" ? workspace.uiText["tech.tags"] : radar.category === "apis" ? workspace.uiText["tech.apiVersions"] : workspace.uiText["tech.kubeletVersions"]; font.bold: true; color: workspace.appearanceColors.text }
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
                model: detail.visible ? workspace.technologyResources(radar.category, radar.selectedKey) : []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    required property int index
                    objectName: "technologyResource_" + index
                    width: referenceList.width
                    SelectableText {
                        objectName: "technologyResourceText_" + index
                        Layout.fillWidth: true
                        text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                        color: workspace.appearanceColors.text
                        wrapMode: TextEdit.NoWrap
                        clip: true
                    }
                    IconButton {
                        objectName: "technologyResourceOpen_" + index
                        glyph: "Search"
                        text: "Inspect resource"
                        onClicked: { workspace.inspectPath(modelData.path); detail.close() }
                    }
                }
            }
            FlatButton {
                objectName: "technologyShowMap"
                Layout.alignment: Qt.AlignRight
                text: workspace.uiText["tech.showOnMap"]
                enabled: !!radar.selected.key
                onClicked: if (workspace.showTechnologyOnMap(radar.category, radar.selectedKey, radar.titleFor(radar.selected))) detail.close()
            }
        }
    }
}
