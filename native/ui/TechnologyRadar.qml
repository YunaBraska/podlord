import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Podlord.Graphics 1.0

Pane {
    id: radar
    objectName: "technologyRadar"
    property string mode: "radar"
    property string category: "software"
    property string searchText: ""
    property bool searchOpen: false
    property string selectedKey: ""
    property string selectedContext: ""
    property var selectedCell: ({})
    property var selectedColumn: ({})
    property string observedSignature: ""
    property string observedSession: ""
    property var changedKeys: []
    readonly property var initialPose: workspace.technologyView
    property bool hasObservedInventory: false
    property double lastPulseAt: 0
    signal searchClosed()
    signal resourceTableRequested(string path)
    readonly property var radarItems: category === "software" ? workspace.technologySoftware : workspace.technologyApis
    readonly property var matrixRows: workspace.technologyMatrix.contexts || []
    readonly property var items: mode === "matrix"
        ? (category === "software" ? workspace.technologyMatrix.software : workspace.technologyMatrix.apis) || []
        : radarItems
    readonly property var matches: searchText === "" ? items : items.filter(item => (item.name + " " + item.source + " "
        + item.versions.map(version => typeof version === "string" ? version
            : version.version + " " + version.image).join(" ")).toLocaleLowerCase().includes(searchText.toLocaleLowerCase()))
    readonly property var chartMatches: mode === "radar" ? matches : []
    readonly property var listMatches: matches.slice().sort((left, right) => {
        const first = left.name.toLocaleLowerCase()
        const second = right.name.toLocaleLowerCase()
        return first.localeCompare(second) || left.key.localeCompare(right.key)
    })
    readonly property var selected: mode === "matrix" ? ({
        key: selectedKey, name: selectedColumn.name || "", source: selectedColumn.source || "",
        type: selectedColumn.type || "", count: selectedCell.count || 0,
        versions: (selectedCell.versionDetails || []).map(version => ({
            version: version.version, image: "", count: version.count}))
    }) : radarItems.find(item => item.key === selectedKey) || ({})
    onModeChanged: {
        selectedKey = ""
        selectedContext = ""
        selectedCell = ({})
        detail.close()
        workspace.setTechnologyMatrixActive(visible && mode === "matrix")
    }
    onVisibleChanged: workspace.setTechnologyMatrixActive(visible && mode === "matrix")
    Component.onDestruction: workspace.setTechnologyMatrixActive(false)
    function identityColor(item) {
        return workspace.resourceIdentityColor(item.type === "image" ? item.key
            : item.type === "kubelet" ? "Node" : item.name)
    }
    function itemBorderColor(item) {
        return item.severity > 1 ? workspace.appearanceColors.danger
            : item.severity > 0 ? workspace.appearanceColors.warning
            : workspace.appearanceColors.success
    }
    function referenceColor(reference) {
        return reference.severity > 1 ? workspace.appearanceColors.danger
            : reference.severity > 0 ? workspace.appearanceColors.warning
            : workspace.resourceIdentityColor(reference.kind)
    }
    function titleFor(item) {
        if (mode === "matrix") return item.name
        const variants = item.versions || []
        const tagged = variants.filter(value => value.version && !value.version.startsWith("sha256:"))
            .sort((left, right) => right.count - left.count)
        const versions = tagged.map(value => value.version).filter((value, index, all) => all.indexOf(value) === index)
        const shown = versions.slice(0, 2).join(", ")
        const version = shown + (versions.length > 2 ? " +" + (versions.length - 2) : "")
        return item.name + (version ? " " + version : "") + " (" + item.count + ")"
    }
    onCategoryChanged: {
        search.text = ""
        selectedKey = ""
        selectedContext = ""
        selectedCell = ({})
        detail.close()
        hasObservedInventory = false
        changedKeys = []
        changePulse.stop()
        changeWave.opacity = 0
        chartViewport.centerView()
        if (chartViewport.poseRestored) {
            chartViewport.userInteracted = true
            chartViewport.rememberPose()
        }
        inventoryUpdate.restart()
    }
    onSearchOpenChanged: if (!searchOpen) {
        search.text = ""
        chartViewport.centerView()
        if (chartViewport.poseRestored) {
            chartViewport.userInteracted = true
            chartViewport.rememberPose()
        }
    }
    function focusSearch() { if (searchOpen) search.forceActiveFocus() }
    function recordInventory() {
        if (observedSession !== workspace.currentSession) {
            observedSession = workspace.currentSession
            hasObservedInventory = false
            changedKeys = []
            selectedKey = ""
            detail.close()
            chartViewport.poseRestored = false
            chartViewport.userInteracted = false
            poseUpdate.restart()
        }
        if (!workspace.technologyReady || (!hasObservedInventory && workspace.syncLoading)) return
        const observations = radarItems.map(item => [item.key, item.count, item.severity,
            item.versions.map(version => [version.version, version.image])])
        const signature = JSON.stringify(observations)
        if (hasObservedInventory && signature !== observedSignature && radar.visible) {
            const previous = new Map(JSON.parse(observedSignature).map(item => [item[0], JSON.stringify(item)]))
            changedKeys = observations.filter(item => previous.get(item[0]) !== JSON.stringify(item)).map(item => item[0])
            const now = Date.now()
            if (now - lastPulseAt >= 5000) {
                lastPulseAt = now
                if (!workspace.alerts.reducedMotion) changePulse.restart()
                workspace.alerts.previewSound("radar-sweep")
            }
        }
        observedSignature = signature
        hasObservedInventory = true
        if (!chartViewport.poseRestored) poseUpdate.restart()
    }
    Timer { id: inventoryUpdate; interval: 0; onTriggered: radar.recordInventory() }
    Component.onCompleted: inventoryUpdate.restart()
    Connections {
        target: workspace
        function onTechnologyInventoryChanged() {
            inventoryUpdate.restart()
            if (!chartViewport.poseRestored) poseUpdate.restart()
        }
        function onTechnologyMatrixChanged() {
            if (radar.mode !== "matrix" || !radar.selectedContext || !radar.selectedKey) return
            const row = (workspace.technologyMatrix.contexts || []).find(value => value.id === radar.selectedContext)
            const cell = row && row[radar.category] ? row[radar.category][radar.selectedKey] : null
            if (!cell || !cell.count) {
                detail.close()
                radar.selectedKey = ""
                radar.selectedContext = ""
                radar.selectedCell = ({})
                return
            }
            radar.selectedCell = cell
        }
        function onChanged() { if (!radar.hasObservedInventory && !workspace.syncLoading) inventoryUpdate.restart() }
    }
    function openItem(item) {
        selectedKey = item.key
        const listIndex = listMatches.findIndex(candidate => candidate.key === item.key)
        if (listIndex >= 0) inventoryList.positionViewAtIndex(listIndex, ListView.Contain)
        if (mode === "matrix") {
            matrixView.focusColumn(item.key)
            return
        }
        const markerIndex = matches.findIndex(candidate => candidate.key === item.key)
        if (markerIndex >= 0) {
            chartViewport.focusMarker(markerIndex)
            const marker = markers.itemAt(markerIndex)
            if (marker) marker.forceActiveFocus()
        }
        detail.open()
    }
    function openMatrixCell(session, column, cell) {
        selectedKey = column.key
        selectedContext = session.id
        selectedColumn = column
        selectedCell = cell
        detail.open()
    }
    padding: 0
    background: Rectangle { color: workspace.appearanceColors.radarGlass }
    contentItem: Item {
        SplitView {
            anchors.fill: parent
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
                    visible: radar.mode === "radar"
                    anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 8
                    z: 10
                    spacing: 4
                    IconButton { objectName: "technologyZoomOut"; glyph: "ZoomOut"; text: "Zoom out"; onClicked: chartViewport.zoomBy(1 / 1.18, chartViewport.width / 2, chartViewport.height / 2) }
                    IconButton { objectName: "technologyZoomIn"; glyph: "ZoomIn"; text: "Zoom in"; onClicked: chartViewport.zoomBy(1.18, chartViewport.width / 2, chartViewport.height / 2) }
                }
                SelectableText {
                    visible: radar.mode === "radar"
                    anchors.left: parent.left; anchors.top: parent.top
                    anchors.margins: 12
                    z: 10
                    text: workspace.uiText["tech.title"]
                    font.bold: true
                    color: workspace.appearanceColors.text
                    wrapMode: TextEdit.NoWrap
                }
                RadarWater {
                    anchors.fill: parent
                    z: -1
                    color: "#061621"
                    viewPose: ({x: (plot.x - chartViewport.contentX) / chartViewport.zoom,
                        y: (plot.y - chartViewport.contentY) / chartViewport.zoom, zoom: chartViewport.zoom})
                    speedPercent: workspace.radarWaterEnabled ? workspace.radarWaterSpeedPercent : 0
                    playing: radar.visible && radar.mode === "radar" && speedPercent > 0 && !workspace.alerts.reducedMotion
                }
                Flickable {
                    id: chartViewport
                    objectName: "technologyViewport"
                    visible: radar.mode === "radar"
                    anchors.fill: parent
                    clip: true
                    interactive: true
                    flickableDirection: Flickable.HorizontalAndVerticalFlick
                    flickDeceleration: 3000
                    maximumFlickVelocity: 1800
                    readonly property real panMarginX: Math.max(120, width / 2)
                    readonly property real panMarginY: Math.max(120, height / 2)
                    contentWidth: Math.max(width, plot.width * zoom) + panMarginX * 2
                    contentHeight: Math.max(height, plot.height * zoom) + panMarginY * 2
                    boundsBehavior: Flickable.StopAtBounds
                    readonly property real fitZoom: width > 24 && height > 24
                        ? Math.min(2.4, Math.min(height * 0.78,
                            Math.max(120, width - 2 * (plot.labelWidthPixels + plot.markerPixels + 16))) / plot.extent) : 1
                    property real zoomRatio: 1
                    readonly property real zoom: fitZoom * zoomRatio
                    property bool poseRestored: false
                    property bool restoringPose: false
                    property bool userInteracted: false
                    Timer {
                        id: poseUpdate
                        interval: 0
                        onTriggered: {
                            if (!radar.chartMatches.length && !radar.hasObservedInventory) return
                            if (!chartViewport.poseRestored
                                || (!chartViewport.userInteracted && radar.initialPose.zoom > 0))
                                chartViewport.restorePose()
                            else if (chartViewport.zoomRatio === 1) chartViewport.centerView()
                        }
                    }
                    function restorePose() {
                        if (width <= 24 || height <= 24) return
                        restoringPose = true
                        const pose = radar.initialPose
                        zoomRatio = pose.zoom > 0 ? Math.max(1, Math.min(3, pose.zoom / fitZoom)) : 1
                        contentX = zoomRatio === 1 ? panMarginX
                            : Math.max(0, Math.min(contentWidth - width, panMarginX + (pose.x || 0)))
                        contentY = zoomRatio === 1 ? panMarginY
                            : Math.max(0, Math.min(contentHeight - height, panMarginY + (pose.y || 0)))
                        poseRestored = true
                        restoringPose = false
                    }
                    function rememberPose() {
                        if (poseRestored && !restoringPose && radar.visible)
                            workspace.rememberTechnologyView({x: contentX - panMarginX, y: contentY - panMarginY, zoom: zoom})
                    }
                    function centerView() {
                        if (!poseRestored) return
                        restoringPose = true
                        contentX = panMarginX
                        contentY = panMarginY
                        restoringPose = false
                    }
                    Component.onCompleted: poseUpdate.restart()
                    onWidthChanged: poseUpdate.restart()
                    onHeightChanged: poseUpdate.restart()
                    onFitZoomChanged: if (poseRestored) poseUpdate.restart()
                    onMovementEnded: {
                        userInteracted = true
                        rememberPose()
                    }
                    function focusMarker(index) {
                        const marker = markers.itemAt(index)
                        if (!marker) return
                        const x = plot.x + (marker.x + marker.width / 2) * zoom - contentX
                        const y = plot.y + (marker.y + marker.height / 2) * zoom - contentY
                        if (x >= width * 0.08 && x <= width * 0.92
                            && y >= height * 0.08 && y <= height * 0.92) return
                        contentX = Math.max(0, Math.min(contentWidth - width, contentX + x - width / 2))
                        contentY = Math.max(0, Math.min(contentHeight - height, contentY + y - height / 2))
                        userInteracted = true
                        rememberPose()
                    }
                    function zoomBy(factor, x, y) {
                        const next = Math.max(fitZoom, Math.min(fitZoom * 3, zoom * factor))
                        if (next === zoom) return
                        restoringPose = true
                        if (next <= fitZoom + 0.001) {
                            zoomRatio = 1
                            contentX = panMarginX
                            contentY = panMarginY
                            restoringPose = false
                            userInteracted = true
                            rememberPose()
                            return
                        }
                        const anchorX = (contentX + x - plot.x) / zoom
                        const anchorY = (contentY + y - plot.y) / zoom
                        zoomRatio = next / fitZoom
                        const plotX = panMarginX + Math.max(0, (width - plot.width * next) / 2)
                        const plotY = panMarginY + Math.max(0, (height - plot.height * next) / 2)
                        contentX = Math.max(0, Math.min(contentWidth - width, plotX + anchorX * next - x))
                        contentY = Math.max(0, Math.min(contentHeight - height, plotY + anchorY * next - y))
                        restoringPose = false
                        userInteracted = true
                        rememberPose()
                    }
                    WheelHandler {
                        target: null
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        onWheel: function(event) {
                            chartViewport.zoomBy(Math.pow(1.18, (event.pixelDelta.y || event.angleDelta.y) / 120),
                                event.x - chartViewport.contentX, event.y - chartViewport.contentY)
                            event.accepted = true
                        }
                    }
                Item {
                    id: plot
                    readonly property real extent: Math.max(680, radar.chartMatches.length * 15)
                    readonly property real density: Math.min(1, Math.sqrt(20 / Math.max(20, radar.chartMatches.length)))
                    readonly property real available: Math.min(chartViewport.width, chartViewport.height)
                    readonly property real labelPixels: Math.max(12, Math.min(22, available / 38) * density)
                    readonly property real markerPixels: Math.max(22, Math.min(36, available / 25) * density)
                    readonly property real labelWidthPixels: Math.max(116, Math.min(300, available * 0.3) * density)
                    width: extent
                    height: extent
                    x: chartViewport.panMarginX + Math.max(0, (chartViewport.width - width * chartViewport.zoom) / 2)
                    y: chartViewport.panMarginY + Math.max(0, (chartViewport.height - height * chartViewport.zoom) / 2)
                    transformOrigin: Item.TopLeft
                    scale: chartViewport.zoom
                    readonly property real diameter: Math.max(80, extent - 24)
                    readonly property int most: radar.chartMatches.length ? radar.chartMatches[0].count : 0
                    readonly property int least: radar.chartMatches.length ? radar.chartMatches[radar.chartMatches.length - 1].count : 0
                    readonly property var positions: {
                        const items = radar.chartMatches
                        const count = items.length
                        if (!count) return []
                        const equal = plot.most === plot.least
                        const inner = equal ? 0 : Math.min(5, Math.ceil(count * 0.1))
                        const middle = equal ? 0 : Math.min(14, Math.ceil(count * 0.3))
                        const bands = [inner, middle, count - inner - middle]
                        const markerSize = markerPixels / chartViewport.fitZoom
                        const labelHeight = Math.max(20, labelPixels * 1.4) / chartViewport.fitZoom
                        const fontSize = Math.max(workspace.textSizes.caption, labelPixels) / chartViewport.fitZoom
                        const maxLabelWidth = labelWidthPixels / chartViewport.fitZoom
                        const positions = items.map((item, index) => {
                            const band = index < inner ? 0 : index < inner + middle ? 1 : 2
                            const rank = index - (band === 0 ? 0 : band === 1 ? inner : inner + middle)
                            const angle = -Math.PI / 2 + (rank + 0.5) * 2 * Math.PI / bands[band]
                                + [0, 0.32, 0.14][band]
                            const distance = diameter * [0.11, 0.28, 0.42][band]
                            const x = width / 2 + Math.cos(angle) * distance - markerSize / 2
                            const y = height / 2 + Math.sin(angle) * distance - markerSize / 2
                            const title = radar.titleFor(item)
                            const budget = Math.max(8, Math.floor((maxLabelWidth - 4) / (fontSize * 0.64)))
                            let suffix = title.slice(item.name.length)
                            if (suffix.length > budget - 5) suffix = " (" + item.count + ")"
                            const labelText = title.length <= budget ? title
                                : item.name.slice(0, Math.max(3, budget - suffix.length - 1)) + "…" + suffix
                            const labelWidth = Math.min(maxLabelWidth,
                                Math.max(fontSize * 4, labelText.length * fontSize * 0.64 + 4))
                            return {angle, distance, x, y, labelText, labelWidth, labelHeight}
                        })
                        const labels = []
                        const markerBoxes = positions.map(point => ({
                            x: point.x, y: point.y, width: markerSize, height: markerSize
                        }))
                        for (let index = 0; index < count; ++index) {
                            const point = positions[index]
                            const preferredRight = Math.cos(point.angle) >= 0
                            let chosen = null
                            for (const right of [preferredRight, !preferredRight]) {
                                if (chosen) break
                                const baseX = right ? point.x + markerSize + 6 : point.x - point.labelWidth - 6
                                for (let row = 0; row <= Math.ceil(extent / (point.labelHeight + 4)); ++row) {
                                    if (chosen) break
                                    for (const direction of row === 0 ? [0] : [1, -1]) {
                                        const candidate = {
                                            x: baseX,
                                            y: Math.max(2, Math.min(extent - point.labelHeight - 2,
                                                point.y + markerSize / 2 - point.labelHeight / 2
                                                    + direction * row * (point.labelHeight + 4))),
                                            width: point.labelWidth,
                                            height: point.labelHeight
                                        }
                                        if (candidate.x < -maxLabelWidth * 0.6
                                            || candidate.x + candidate.width > extent + maxLabelWidth * 0.6) continue
                                        const overlaps = other => candidate.x < other.x + other.width + 3
                                            && candidate.x + candidate.width + 3 > other.x
                                            && candidate.y < other.y + other.height + 3
                                            && candidate.y + candidate.height + 3 > other.y
                                        if (labels.some(overlaps) || markerBoxes.some(overlaps)) continue
                                        chosen = candidate
                                        break
                                    }
                                }
                            }
                            point.labelX = chosen ? chosen.x : point.x + markerSize + 6
                            point.labelY = chosen ? chosen.y : point.y + markerSize / 2 - point.labelHeight / 2
                            point.labelRight = point.labelX >= point.x + markerSize
                            labels.push({x: point.labelX, y: point.labelY,
                                width: point.labelWidth, height: point.labelHeight})
                        }
                        return positions
                    }
                    Repeater {
                        model: radar.chartMatches.length ? 3 : 0
                        delegate: Rectangle {
                            required property int index
                            objectName: "technologyRing_" + index
                            readonly property var item: radar.chartMatches.length
                                ? radar.chartMatches[index === 0 ? radar.chartMatches.length - 1
                                    : index === 1 ? Math.floor((radar.chartMatches.length - 1) / 2) : 0] : ({})
                            readonly property color ringColor: item.key
                                ? radar.identityColor(item)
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
                    Rectangle {
                        id: changeWave
                        objectName: "technologyChangeWave"
                        anchors.centerIn: parent
                        width: plot.diameter * 0.86
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: 3
                        border.color: workspace.appearanceColors.text
                        opacity: 0
                        scale: 0.1
                        property real progress: 0
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: -5
                            radius: width / 2
                            color: "transparent"
                            border.width: 9
                            border.color: Qt.rgba(workspace.appearanceColors.accent.r,
                                workspace.appearanceColors.accent.g, workspace.appearanceColors.accent.b, 0.16)
                        }
                        SequentialAnimation {
                            id: changePulse
                            ParallelAnimation {
                                NumberAnimation { target: changeWave; property: "progress"; from: 0; to: 1; duration: 4000; easing.type: Easing.Linear }
                                NumberAnimation { target: changeWave; property: "scale"; from: 0.02; to: 1; duration: 1400; easing.type: Easing.Linear }
                                SequentialAnimation {
                                    NumberAnimation { target: changeWave; property: "opacity"; from: 0; to: 0.9; duration: 120 }
                                    NumberAnimation { target: changeWave; property: "opacity"; from: 0.9; to: 0; duration: 1280 }
                                }
                            }
                        }
                    }
                    Repeater {
                        id: markers
                        model: radar.chartMatches
                        delegate: Button {
                            id: marker
                            required property int index
                            required property var modelData
                            readonly property string resourceKind: modelData.type === "image" ? "Pod"
                                : modelData.type === "kubelet" ? "Node" : modelData.name
                            readonly property color resourceColor: radar.identityColor(modelData)
                            readonly property color severityColor: radar.itemBorderColor(modelData)
                            readonly property var position: plot.positions[index] || ({})
                            readonly property real distance: position.distance || 0
                            readonly property real sweepGlow: {
                                if (!changePulse.running || (modelData.severity <= 0
                                        && radar.changedKeys.indexOf(modelData.key) < 0)) return 0
                                const since = changeWave.progress * 4000 - distance / (plot.diameter * 0.43) * 1400
                                return since <= 0 || since >= 2500 ? 0
                                    : since < 100 ? since / 100 : 1 - (since - 100) / 2400
                            }
                            readonly property bool sweepHit: sweepGlow > 0.02
                            readonly property bool selected: radar.selectedKey === modelData.key
                            objectName: "technologyMarker_" + index
                            width: plot.markerPixels / chartViewport.fitZoom; height: width
                            x: position.x || 0
                            y: position.y || 0
                            text: String(modelData.count)
                            Accessible.name: radar.titleFor(modelData)
                            onClicked: radar.openItem(modelData)
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            background: Rectangle {
                                radius: 4
                                color: marker.down || marker.selected
                                    ? workspace.appearanceColors.selection : workspace.appearanceColors.raised
                                border.width: marker.sweepHit ? 4 : marker.activeFocus || marker.selected ? 3 : 2
                                border.color: marker.severityColor
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.margins: -5
                                    radius: parent.radius + 5
                                    color: "transparent"
                                    border.width: 3
                                    border.color: marker.severityColor
                                    opacity: marker.sweepGlow * 0.8
                                }
                            }
                            contentItem: KindGlyph {
                                kind: marker.resourceKind
                                fill: workspace.appearanceColors.inset
                                stroke: marker.resourceColor
                                Accessible.ignored: true
                            }
                            SelectableText {
                                objectName: "technologyMarkerLabel_" + marker.index
                                x: marker.position.labelX - marker.x
                                y: marker.position.labelY - marker.y
                                width: marker.position.labelWidth || 1
                                height: marker.position.labelHeight || 1
                                horizontalAlignment: marker.position.labelRight ? Text.AlignLeft : Text.AlignRight
                                wrapMode: TextEdit.NoWrap
                                clip: true
                                text: marker.position.labelText || radar.titleFor(marker.modelData)
                                color: Qt.rgba(marker.resourceColor.r * (1 - marker.sweepGlow) + workspace.appearanceColors.text.r * marker.sweepGlow,
                                    marker.resourceColor.g * (1 - marker.sweepGlow) + workspace.appearanceColors.text.g * marker.sweepGlow,
                                    marker.resourceColor.b * (1 - marker.sweepGlow) + workspace.appearanceColors.text.b * marker.sweepGlow, 1)
                                font.pixelSize: Math.max(workspace.textSizes.caption, plot.labelPixels) / chartViewport.fitZoom
                                MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton; cursorShape: Qt.PointingHandCursor }
                            }
                        }
                    }
                }
                }
                TechnologyMatrix {
                    id: matrixView
                    anchors.fill: parent
                    z: 2
                    visible: radar.mode === "matrix"
                    rows: radar.matrixRows
                    columns: radar.matches
                    category: radar.category
                    searchText: radar.searchText
                    selectedKey: radar.selectedKey
                    onCellActivated: (session, column, cell) => radar.openMatrixCell(session, column, cell)
                }
                Row {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.topMargin: zoomControls.height + 16
                    anchors.leftMargin: 8
                    spacing: 4
                    z: 11
                    visible: radar.searchOpen
                    TextField {
                        id: search
                        objectName: "technologySearch"
                        width: Math.min(300, chart.width - 64)
                        placeholderText: workspace.uiText["tech.search"]
                        Accessible.name: placeholderText
                        onTextChanged: radar.searchText = text
                        Keys.onEscapePressed: radar.searchClosed()
                    }
                    IconButton { glyph: "Close"; text: workspace.uiText["action.close"]; onClicked: radar.searchClosed() }
                }
            }
            Item {
                SplitView.fillWidth: radar.width < 720
                SplitView.fillHeight: true
                SplitView.preferredWidth: radar.width >= 720 ? Math.min(392, radar.width * 0.35) : radar.width
                SplitView.minimumWidth: 220
                SplitView.minimumHeight: 130
                HealthStrip {
                    objectName: "technologyHealthStrip"
                    anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        FlatButton {
                            objectName: "technologyRadarMode"
                            text: workspace.uiText["tech.radarMode"]
                            checkable: true; checked: radar.mode === "radar"
                            onClicked: radar.mode = "radar"
                        }
                        FlatButton {
                            objectName: "technologyMatrixMode"
                            text: workspace.uiText["tech.matrixMode"]
                            checkable: true; checked: radar.mode === "matrix"
                            onClicked: radar.mode = "matrix"
                        }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        SelectableText {
                            objectName: "technologyCount"
                            Layout.fillWidth: true
                            text: String(radar.items.length)
                            Accessible.name: text + " " + (radar.category === "software" ? workspace.uiText["tech.software"] : workspace.uiText["tech.apiKinds"])
                            color: workspace.appearanceColors.muted
                            wrapMode: TextEdit.NoWrap
                        }
                        IconButton {
                            objectName: "technologySoftware"
                            glyph: "Pod"
                            text: workspace.uiText["tech.software"]
                            checkable: true; checked: radar.category === "software"
                            onClicked: radar.category = "software"
                        }
                        IconButton {
                            objectName: "technologyApis"
                            glyph: "CustomResourceDefinition"
                            text: workspace.uiText["tech.apiKinds"]
                            checkable: true; checked: radar.category === "apis"
                            onClicked: radar.category = "apis"
                        }
                        AudioControls { prefix: "technology" }
                    }
                    ListView {
                    id: inventoryList
                    objectName: "technologyList"
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true
                    model: radar.listMatches
                    reuseItems: true
                    ScrollBar.vertical: ScrollBar {}
                    delegate: FlatButton {
                    required property int index
                    required property var modelData
                    readonly property bool selected: radar.selectedKey === modelData.key
                    objectName: "technologyRow_" + index
                    width: inventoryList.width
                    text: radar.titleFor(modelData)
                    Accessible.name: (index + 1) + ". " + text + ", " + modelData.source
                    onClicked: radar.openItem(modelData)
                    background: Rectangle {
                        color: parent.down || parent.selected ? workspace.appearanceColors.selection
                            : parent.hovered ? workspace.appearanceColors.raised : "transparent"
                        border.width: parent.activeFocus ? 1 : 0
                        border.color: workspace.appearanceColors.accent
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        KindGlyph {
                            Layout.preferredWidth: 20; Layout.preferredHeight: 20
                            kind: modelData.type === "image" ? "Pod" : modelData.type === "kubelet" ? "Node" : modelData.name
                            fill: workspace.appearanceColors.inset
                            stroke: radar.identityColor(modelData)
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
                                color: radar.identityColor(modelData)
                                TapHandler { onTapped: radar.openItem(modelData) }
                                MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton; cursorShape: Qt.PointingHandCursor }
                            }
                            SelectableText {
                                Layout.fillWidth: true
                                text: modelData.source + "  ·  " + modelData.versions.map(version => typeof version === "string"
                                    ? version : version.version || workspace.uiText["tech.noTag"])
                                    .filter((value, index, all) => all.indexOf(value) === index).join(", ")
                                wrapMode: TextEdit.NoWrap
                                horizontalAlignment: Text.AlignLeft
                                clip: true
                                color: workspace.appearanceColors.muted
                                font.pixelSize: workspace.textSizes.caption
                                TapHandler { onTapped: radar.openItem(modelData) }
                                MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton; cursorShape: Qt.PointingHandCursor }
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
                    text: radar.mode === "matrix"
                        ? (radar.matrixRows.length === 0
                            ? (workspace.tabs.length ? workspace.uiText["tech.indexing"] : workspace.uiText["tech.noOpenContexts"])
                            : radar.searchText !== "" ? workspace.uiText["tech.noMatch"] : workspace.uiText["tech.emptyMatrix"])
                        : !workspace.technologyReady || (!workspace.initialSyncComplete && workspace.syncLoading)
                        ? workspace.uiText["tech.indexing"]
                        : radar.searchText !== "" ? workspace.uiText["tech.noMatch"] : workspace.uiText["tech.empty"]
                    color: workspace.appearanceColors.muted
                }
                }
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
        height: Math.min(parent.height - 24, Math.max(300, 180
            + Math.min(240, (radar.selected.versions || []).length * (radar.selected.type === "image" ? 60 : 32))
            + Math.min(350, (radar.selected.count || 0) * 44)))
        padding: 14
        title: (radar.mode === "matrix" && radar.selectedContext
            ? (radar.matrixRows.find(row => row.id === radar.selectedContext)?.name || "") + " / " : "")
            + (radar.selected.name || workspace.uiText["tech.title"])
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
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 4
                SelectableText {
                    objectName: "technologyCountLabel"
                    Layout.preferredWidth: 104
                    text: radar.selected.type === "image" ? workspace.uiText["tech.pods"]
                        : radar.selected.type === "kubelet" ? workspace.uiText["tech.nodes"] : workspace.uiText["tech.resources"]
                    color: workspace.appearanceColors.muted
                }
                SelectableText {
                    objectName: "technologyCountValue"
                    Layout.fillWidth: true
                    text: String(radar.selected.count || 0)
                    color: workspace.appearanceColors.accent
                }
                SelectableText {
                    Layout.preferredWidth: 104
                    visible: radar.selected.type !== "kubelet"
                    text: radar.selected.type === "image" ? workspace.uiText["tech.repository"] : workspace.uiText["tech.apiGroup"]
                    color: workspace.appearanceColors.muted
                }
                SelectableText {
                    objectName: "technologySourceValue"
                    Layout.fillWidth: true
                    visible: radar.selected.type !== "kubelet"
                    text: radar.selected.source || ""
                    color: workspace.appearanceColors.text
                    wrapMode: TextEdit.WrapAnywhere
                }
            }
            ListView {
                objectName: "technologyVersions"
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(240, Math.max(36, contentHeight))
                clip: true
                model: radar.selected.versions || []
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: ColumnLayout {
                    required property int index
                    required property var modelData
                    width: ListView.view.width
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        SelectableText { Layout.preferredWidth: 104; text: workspace.uiText["tech.version"]; color: workspace.appearanceColors.muted }
                        SelectableText {
                            objectName: "technologyVersionValue_" + index
                            Layout.fillWidth: true
                            text: modelData.version || workspace.uiText["tech.noTag"]
                            color: workspace.appearanceColors.text
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        visible: radar.selected.versions.length > 1
                        SelectableText {
                            Layout.preferredWidth: 104
                            text: radar.selected.type === "image" ? workspace.uiText["tech.pods"]
                                : radar.selected.type === "kubelet" ? workspace.uiText["tech.nodes"] : workspace.uiText["tech.resources"]
                            color: workspace.appearanceColors.muted
                        }
                        SelectableText { Layout.fillWidth: true; text: String(modelData.count); color: workspace.appearanceColors.text }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        visible: radar.selected.type === "image" && radar.mode === "radar"
                        SelectableText { Layout.preferredWidth: 104; text: workspace.uiText["tech.image"]; color: workspace.appearanceColors.muted }
                        SelectableText {
                            objectName: "technologyImageValue_" + index
                            Layout.fillWidth: true
                            text: modelData.image || ""
                            color: workspace.appearanceColors.text
                            wrapMode: TextEdit.WrapAnywhere
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        visible: index < radar.selected.versions.length - 1
                        color: workspace.appearanceColors.border
                    }
                }
            }
            Label { text: workspace.uiText["tech.resources"]; font.bold: true; color: workspace.appearanceColors.text }
            ListView {
                id: referenceList
                objectName: "technologyResources"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                model: !detail.visible || !radar.selected.key ? []
                    : radar.mode === "matrix" ? (radar.selectedCell.count > 0
                        ? workspace.technologyMatrixResources(radar.selectedContext, radar.category, radar.selectedKey) : [])
                    : workspace.technologyResources(radar.category, radar.selectedKey)
                reuseItems: true
                ScrollBar.vertical: ScrollBar {}
                delegate: FlatButton {
                    id: referenceButton
                    required property var modelData
                    required property int index
                    objectName: "technologyResourceOpen_" + index
                    width: referenceList.width
                    text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                    function inspect() {
                        if (radar.mode === "matrix" && !workspace.activate(radar.selectedContext)) return
                        if (workspace.inspectPath(modelData.path)) detail.close()
                    }
                    onClicked: inspect()
                    background: Rectangle {
                        color: referenceButton.down || referenceButton.hovered ? workspace.appearanceColors.raised : "transparent"
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: workspace.appearanceColors.border }
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        KindGlyph {
                            Layout.preferredWidth: 18; Layout.preferredHeight: 18
                            kind: modelData.kind
                            fill: workspace.appearanceColors.inset
                            stroke: radar.referenceColor(modelData)
                            Accessible.ignored: true
                        }
                        SelectableText {
                            objectName: "technologyResourceText_" + index
                            Layout.fillWidth: true
                            text: modelData.kind + "  " + (modelData.namespace ? modelData.namespace + "/" : "") + modelData.name
                            color: radar.referenceColor(modelData)
                            wrapMode: TextEdit.NoWrap
                            clip: true
                            TapHandler { onTapped: referenceButton.inspect() }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                        IconButton {
                            objectName: "technologyResourceTable_" + index
                            glyph: "Pod"
                            glyphColor: radar.referenceColor(modelData)
                            text: workspace.uiText["tech.showInResources"]
                            onClicked: {
                                if (radar.mode === "matrix" && !workspace.activate(radar.selectedContext)) return
                                radar.resourceTableRequested(modelData.path); detail.close()
                            }
                        }
                        IconButton {
                            objectName: "technologyResourceMap_" + index
                            Layout.alignment: Qt.AlignRight
                            glyph: "Cluster"
                            glyphColor: radar.referenceColor(modelData)
                            text: workspace.uiText["tech.showOnMap"]
                            onClicked: {
                                if (radar.mode === "matrix" && !workspace.activate(radar.selectedContext)) return
                                if (workspace.showResourceOnMap(modelData.path)) detail.close()
                            }
                        }
                    }
                }
            }
        }
    }
}
