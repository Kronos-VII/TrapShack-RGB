import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TrapShack 1.0

/* Monitoring: the readings that matter, temperatures and load over time,
   every fan, the pump, and how low and high every reading went */
ScrollPage {
    id: page
    objectName: "tempsPage"
    spacing: px(16)
    readonly property bool narrow: width < px(1180)
    /* A stretch looked at closely, on every chart here and in the summary */
    property var part: null
    Connections { target: root; function onHistoryMinutesChanged() { page.part = null } }
    property string tab: "charts"           /* or sensors: every reading */
    property var every: ({ parts: [] })
    function readSensors(restart) { app.readSensors(restart) }
    onTabChanged: { root.everySensor = tab === "sensors"; if(root.everySensor) readSensors(false) }
    Connections {
        target: app
        function onSensorsRead(read) { page.every = read }
        function onFansChanged() { if(page.visible && page.tab === "sensors") page.readSensors(false) }
    }
    /* While you last played; looked up when the page is opened, not with every reading */
    property var session: null
    function findSession() { if(visible) session = root.lastSession() }
    onVisibleChanged: findSession()
    Component.onCompleted: findSession()
    Connections { target: root; function onSessionTimesChanged() { page.findSession() } }
    property var hidden: ({})               /* line key -> switched off in the legend */
    readonly property real spare: narrow ? 0 : Math.max(0, room - tabs.implicitHeight - px(104) - px(320) - px(205) - spacing * 3 - 1)

    readonly property var loadLines: [
        { key: "cpuLoad", name: "CPU Usage", color: theme.accent, on: true, value: app.cpuLoad, tip: app.cpuName },
        { key: "gpuLoad", name: "GPU Usage", color: theme.second, on: true, value: app.gpuLoad, tip: app.gpuName },
        { key: "memory",  name: "Memory", color: theme.third, dashed: true, on: app.memoryTotal > 0, value: root.memoryLoad, tip: app.memoryTotal > 0 ? app.memoryUsed.toFixed(1) + " of " + app.memoryTotal.toFixed(1) + " GB in use" : "" }
    ]
    /* A cooler has one pump; where there are more, each has its row too */
    readonly property var rows: root.pumps.length > 1 ? app.fans : app.fans.filter(function(f) { return !f.pump })
    /* Every reading and how far it went over the time shown; now: what it says this moment */
    readonly property var sensors: [
        { key: "cpu", name: "CPU", unit: root.degree, now: app.cpuTemp }, { key: "gpu", name: "GPU", unit: root.degree, now: app.gpuTemp }, { key: "liquid", name: "Liquid", unit: root.degree, now: app.liquidTemp },
        { key: "vrm", name: "VRM", unit: root.degree, now: app.vrmTemp }, { key: "pump", name: "Pump", unit: "RPM", now: root.pumpRpm },
        { key: "cpuLoad", name: "CPU Load", unit: "%", now: app.cpuLoad }, { key: "gpuLoad", name: "GPU Load", unit: "%", now: app.gpuLoad }, { key: "memory", name: "Memory", unit: "%", now: root.memoryLoad },
        { key: "fans", name: "Fans", unit: "RPM", now: root.fanRpm }
    ]

    Card {
        id: tabs
        Layout.fillWidth: true
        implicitHeight: px(56)
        Segmented {
            objectName: "monitoringTabs"
            x: px(4); anchors.verticalCenter: parent.verticalCenter; height: px(48); wide: px(page.narrow ? 170 : 246)
            options: [ { text: "Charts", value: "charts", icon: icons.pulse }, { text: "All Sensors", value: "sensors", icon: icons.temp } ]; current: page.tab; onPicked: (v) => page.tab = v
        }
        RowLayout {
            anchors.right: parent.right; anchors.rightMargin: px(10); anchors.verticalCenter: parent.verticalCenter
            spacing: px(12)
            Text { visible: page.tab === "sensors" && page.every.since > 0 && !page.narrow; text: "Low and high since " + root.hour(page.every.since || 0); color: theme.text2; font.family: theme.body; font.pixelSize: px(16) }
            Btn { visible: page.tab === "charts" && page.session !== null; enabled: page.part !== page.session; text: "Last Session"; icon: icons.clock; implicitHeight: px(38); tip: "Every chart, and the lowest, average and highest, while the Gaming View was last open"; onClicked: page.part = page.session }
            Btn { visible: page.tab === "sensors" && page.every.parts.length > 0; implicitWidth: px(42); implicitHeight: px(38); icon: icons.copy; iconSize: px(21); tip: "Copy every reading, to send or keep"; onClicked: app.copyText(list.written()) }
            Btn { visible: page.tab === "sensors"; text: "Start Over"; icon: icons.undo; implicitHeight: px(38); tip: "Low and high count from now on"; onClicked: page.readSensors(true) }
            Btn { text: "Gaming View"; icon: icons.game; implicitHeight: px(38); tip: "Your temperatures in a small window, and the app out of the way while you play"; onClicked: app.openGamingView() }
        }
    }

    AllSensors { id: list; visible: page.tab === "sensors"; Layout.fillWidth: true; sensors: page.every; least: page.room - tabs.implicitHeight - page.spacing }

    /* Five in a row, or three over two that fill the width as well */
    Grid {
        id: stats
        visible: page.tab === "charts"
        readonly property real one: (width - spacing * 4) / 5
        Layout.fillWidth: true
        columns: page.narrow ? 1 : 2
        spacing: px(13)
        RowLayout {
            width: page.narrow ? stats.width : stats.one * 3 + stats.spacing * 2
            spacing: stats.spacing
            Stat { icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: root.degree; celsius: app.cpuTemp; detail: app.cpuLoad >= 0 ? Math.round(app.cpuLoad) + " % Load" : ""; series: "cpu" }
            Stat { icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: root.degree; celsius: app.gpuTemp; detail: app.gpuLoad >= 0 ? Math.round(app.gpuLoad) + " % Load" : ""; series: "gpu" }
            Stat { icon: icons.drop; label: "Liquid"; value: root.shown(app.liquidTemp); unit: root.degree; celsius: app.liquidTemp; detail: app.liquidTemp > 0 ? "AIO Coolant" : ""; series: "liquid" }
        }
        RowLayout {
            width: page.narrow ? stats.width : stats.one * 2 + stats.spacing
            spacing: stats.spacing
            Stat { icon: icons.fan; label: "Fans"; value: root.speed(root.fanRpm); unit: "RPM"; detail: root.fanRpm >= 0 ? "Avg Speed" : ""; series: "fans"; open: "fans" }
            Stat { icon: icons.cooler; label: "Pump"; value: root.speed(root.pumpRpm); unit: "RPM"; detail: root.pumpRpm >= 0 ? "AIO Pump" : ""; series: "pump"; open: "fans" }
        }
    }

    GridLayout {
        visible: page.tab === "charts"
        Layout.fillWidth: true
        columns: page.narrow ? 1 : 2
        columnSpacing: px(20); rowSpacing: page.spacing
        Over { title: "Temperature Monitoring"; lines: root.temperatureLines; chartName: "readings"; zoom: true }
        Over { title: "System Utilization"; lines: page.loadLines; unit: " %"; ceiling: 100 }
    }

    GridLayout {
        visible: page.tab === "charts"
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 3
        columnSpacing: px(15); rowSpacing: page.spacing
        Low {
            Layout.preferredWidth: 393
            PanelHead {
                id: fansHead
                text: "Fan Speeds"; icon: icons.fan; size: px(21)
                Btn { icon: icons.pulse; iconSize: px(22); variant: "ghost"; implicitWidth: px(36); implicitHeight: px(34); tip: "Speeds over time"; onClicked: speeds.open() }
            }
            ListView {
                id: speedList
                /* Five fans fit without scrolling; with more, whole rows show */
                readonly property int  fit: Math.max(1, Math.floor(height / px(30)))
                readonly property bool scrolls: page.rows.length > fit
                readonly property real rowHeight: Math.min(px(48), height / Math.max(1, Math.min(fit, page.rows.length)))
                x: px(16); y: fansHead.height + px(2); width: parent.width - px(30); height: parent.height - y - px(6)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinBar { }
                model: page.rows.length
                delegate: Item {
                    id: row
                    readonly property var fan: page.rows[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, percent: -1 })
                    width: speedList.width - (speedList.scrolls ? px(9) : 0); height: speedList.rowHeight
                    Rectangle { visible: index > 0; width: parent.width; height: 1; color: theme.line }
                    Item {
                        width: px(31); height: Math.min(px(29), row.height - px(4)); x: px(5); anchors.verticalCenter: parent.verticalCenter
                        Surface { look: SurfaceArt.Badge; radius: px(7) }
                        FanRotor { anchors.centerIn: parent; width: px(22); height: width; rpm: root.inFront && page.visible ? row.fan.rpm : 0; color: theme.text }
                    }
                    Text { id: called; x: px(46); width: fast.x - x - px(6); anchors.verticalCenter: parent.verticalCenter; text: row.fan.name; color: theme.text; font.family: theme.body; font.pixelSize: px(16); elide: Text.ElideRight }
                    Text { id: fast; x: bar.x - width - px(12); anchors.verticalCenter: parent.verticalCenter; text: row.fan.hasRpm && row.fan.rpm >= 0 ? root.speed(row.fan.rpm) + " RPM" : "--"; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
                    Track { id: bar; x: parent.width - width - px(54); width: Math.max(px(50), Math.min(px(114), speedList.width - px(318))); anchors.verticalCenter: parent.verticalCenter; part: row.fan.percent / 100 }
                    Text { anchors.right: parent.right; anchors.rightMargin: px(4); anchors.verticalCenter: parent.verticalCenter; text: row.fan.percent >= 0 ? Math.round(row.fan.percent) + " %" : "--"; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
                    HoverHandler { id: over }
                    Tip { visible: over.hovered && text !== ""; text: [called.truncated ? row.fan.name : "", root.peak("fan:" + row.fan.id, " RPM")].filter(Boolean).join("\n"); delay: 500 }
                }
            }
            Nothing { visible: page.rows.length === 0; text: "No fan reports its speed yet." }
        }
        Low {
            Layout.preferredWidth: 370
            PanelHead { id: pumpHead; text: "Pump Monitoring"; icon: icons.cooler; size: px(21) }
            Spark {
                readonly property var range: root.rangeOf("pump", root.historyMinutes, 200)
                visible: root.pumpRpm >= 0
                x: px(18); width: parent.width - px(34); y: pumpHead.height + px(54); height: duty.y - y - px(2)
                points: root.series("pump", root.historyMinutes, range[0], range[1])
                color: theme.bright; lineWidth: px(3); fill: 0.8
            }
            Row {
                visible: root.pumpRpm >= 0
                x: px(22); y: pumpHead.height + px(8)
                spacing: px(9)
                Text { id: pumpNow; text: root.speed(root.pumpRpm); color: theme.text; font.family: theme.display; font.pixelSize: px(40); font.weight: Font.Bold; font.features: { "tnum": 1 } }
                Text { anchors.baseline: pumpNow.baseline; text: "RPM"; color: theme.text; font.family: theme.body; font.pixelSize: px(23) }
            }
            Item {
                id: duty
                visible: root.pumpRpm >= 0
                x: px(11); width: parent.width - px(20); height: px(52); anchors.bottom: parent.bottom; anchors.bottomMargin: px(7)
                Surface { look: SurfaceArt.Tile }
                Text { x: px(14); y: px(6); text: "Pump Duty"; color: theme.text; font.family: theme.body; font.pixelSize: px(16) }
                Text { anchors.right: parent.right; anchors.rightMargin: px(12); y: px(6); text: root.pumpPercent >= 0 ? root.pumpPercent + " %" : "--"; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
                Track { x: px(13); width: parent.width - px(26); y: px(34); part: root.pumpPercent / 100 }
            }
            Nothing { visible: root.pumpRpm < 0; text: "No pump reports its speed." }
        }
        Low {
            Layout.preferredWidth: 557; Layout.columnSpan: page.narrow ? 2 : 1
            PanelHead { id: sensorsHead; text: "Sensor Summary"; aside: "(" + (page.part ? root.hour(page.part.end - page.part.minutes * 60000) + " \u2013 " + root.hour(page.part.end) : root.lately) + ")"; icon: icons.pulse; size: px(21) }
            Rectangle { x: parent.width / 2; y: sensorsHead.height + px(10); width: 1; height: parent.height - y - px(14); color: theme.lineHi }
            Repeater {
                model: 2
                Summary { x: index * parent.width / 2 + px(index === 0 ? 22 : 18); y: sensorsHead.height + px(4); width: parent.width / 2 - px(40); height: parent.height - y - px(8); list: index === 0 ? page.sensors.slice(0, 5) : page.sensors.slice(5) }
            }
        }
    }

    Sheet {
        id: speeds
        parent: root
        title: "Speeds Over Time"
        subtitle: "The average of your fans, and the pump."
        panelWidth: Math.min(root.width - px(80), px(1000))
        readonly property var lines: [
            { key: "fans", name: "Fans", color: theme.accent, on: root.caseFans.length > 0, value: root.fanRpm },
            { key: "pump", name: "Pump", color: theme.third, on: root.pumps.length > 0, value: root.pumpRpm }
        ]
        HistoryChart { Layout.fillWidth: true; Layout.preferredHeight: px(330); minutes: root.historyMinutes; part: page.part; onLooked: (part) => page.part = part; unit: " RPM"; lines: speeds.lines }
        Legend { Layout.fillWidth: true; Layout.preferredHeight: px(36); lines: speeds.lines; unit: " RPM" }
        RowLayout {
            Layout.fillWidth: true
            SpanPicker { }
            WholeSpan { visible: page.part !== null; onClicked: page.part = null }
            Item { Layout.fillWidth: true }
            Btn { text: "Done"; variant: "primary"; onClicked: speeds.close() }
        }
    }

    component Stat: StatCard { Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: px(104) }
    component Low: Card { Layout.fillWidth: true; implicitHeight: px(205) + page.spare * 0.25; look: SurfaceArt.PanelLit }
    /* Lowest, average and highest of a few readings. One the PC doesn't give says so */
    component Summary: Item {
        id: summary
        property var list
        readonly property real step: height / 6
        Repeater {
            model: ["Low", "Avg", "High"]
            Figure { place: index; height: summary.step; text: modelData; color: theme.text2 }
        }
        Repeater {
            model: summary.list.length
            Item {
                id: line
                readonly property var sensor: summary.list[index]
                readonly property bool given: root.real(sensor.key, sensor.now)
                readonly property var ends: page.visible && given ? page.part ? root.extremes(sensor.key, page.part.minutes, page.part.end) : root.extremes(sensor.key, root.historyMinutes) : []
                y: (index + 1) * summary.step; width: summary.width; height: summary.step
                Text { id: called; anchors.verticalCenter: parent.verticalCenter; text: line.sensor.name; color: theme.text; font.family: theme.body; font.pixelSize: px(16) }
                Text { anchors.baseline: called.baseline; anchors.left: called.right; anchors.leftMargin: px(6); text: line.sensor.unit; color: theme.muted; font.family: theme.body; font.pixelSize: px(14) }
                Repeater {
                    model: line.given ? [line.ends[0], line.ends[2], line.ends[1]] : []
                    Figure { place: index; height: line.height; text: isFinite(modelData) ? root.figure(line.sensor.key, modelData) : "--"; color: isFinite(modelData) ? root.tone(line.sensor.key, modelData) : theme.text }
                }
                Text { visible: !line.given; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "Not reported"; color: theme.muted; font.family: theme.body; font.pixelSize: px(15) }
            }
        }
    }
    component Figure: Text {
        property int place
        x: parent.width - (3 - place) * px(50); width: px(50)
        horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter
        font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 }
    }
    component Nothing: Text { anchors.centerIn: parent; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }

    /* The names of the lines; a click hides one */
    component Legend: Item {
        id: legend
        property var lines
        property string unit
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            height: parent.height
            spacing: px(page.narrow ? 24 : 40)
            Repeater {
                model: legend.lines.length
                Item {
                    id: key
                    readonly property var line: legend.lines[index] || ({ key: "", name: "", color: theme.accent, on: false, value: -1 })
                    readonly property bool on: page.hidden[line.key] !== true
                    visible: line.on
                    width: says.x + says.implicitWidth + px(4); height: parent.height
                    opacity: on ? 1 : 0.4
                    LineKey { width: px(20); height: px(20); anchors.verticalCenter: parent.verticalCenter; line: key.line }
                    Text { id: words; x: px(33); anchors.verticalCenter: parent.verticalCenter; text: key.line.name; color: theme.text; font.family: theme.body; font.pixelSize: px(17); font.strikeout: !key.on }
                    Text { id: says; anchors.left: words.right; anchors.leftMargin: px(9); anchors.baseline: words.baseline; text: "(" + (key.line.value >= 0 ? root.figure(key.line.key, key.line.value) + (legend.unit || " " + root.degree) : "--") + ")"; color: root.tone(key.line.key, key.line.value); font.family: theme.body; font.pixelSize: px(17); font.strikeout: !key.on; font.features: { "tnum": 1 } }
                    Clickable { id: km; name: (key.on ? "Hide " : "Show ") + key.line.name; round: theme.rSmall; anchors.fill: parent; onClicked: { var h = Object.assign({}, page.hidden); h[key.line.key] = key.on; page.hidden = h } }
                    Tip { visible: km.containsMouse && text !== ""; text: key.line.tip || ""; delay: 400 }
                }
            }
        }
    }
    component Over: Card {
        id: over
        property string title
        property var lines
        property string unit
        property string chartName
        property real ceiling: 0
        property bool zoom: false
        Layout.fillWidth: true; Layout.preferredWidth: 665
        implicitHeight: px(320) + page.spare * 0.75
        look: SurfaceArt.PanelLit
        PanelHead { id: head; text: over.title; WholeSpan { visible: page.part !== null; onClicked: page.part = null } SpanPicker { implicitWidth: px(174) } }
        HistoryChart {
            objectName: over.chartName
            x: px(4); width: parent.width - px(26); y: head.height + px(8); height: parent.height - y - px(48)
            minutes: root.historyMinutes; part: page.part; onLooked: (part) => page.part = part; unit: over.unit; ceiling: over.ceiling; zoom: over.zoom
            lines: over.lines.map(function(l) { return { key: l.key, color: l.color, dashed: l.dashed, on: l.on && page.hidden[l.key] !== true } })
        }
        Legend { width: parent.width; height: px(36); anchors.bottom: parent.bottom; anchors.bottomMargin: px(9); lines: over.lines; unit: over.unit }
    }
}
