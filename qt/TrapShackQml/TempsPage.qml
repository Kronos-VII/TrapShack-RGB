import QtQuick
import QtQuick.Layouts

/* Monitoring: the readings that matter, any group of them over time, and
   how busy the processor, graphics card and memory are */
ScrollPage {
    id: page
    objectName: "tempsPage"
    property string tab: "temperature"
    property var hidden: ({})               /* line key -> switched off in the legend */

    readonly property var groups: ({
        "temperature": root.temperatureLines,
        "utilization": [ { key: "cpuLoad", name: "CPU", color: theme.accent, on: true, value: app.cpuLoad },
                         { key: "gpuLoad", name: "GPU", color: theme.second, on: true, value: app.gpuLoad },
                         { key: "memory",  name: "Memory", color: theme.third, dashed: true, on: app.memoryTotal > 0, value: root.memoryLoad } ],
        "fans": [ { key: "fans", name: "Case fans", color: theme.accent, on: root.caseFans.length > 0, value: root.fanRpm } ],
        "pump": [ { key: "pump", name: "Pump", color: theme.accent, on: root.pumps.length > 0, value: root.pumpRpm } ]
    })
    readonly property var lines: groups[tab].filter(function(l) { return l.on })
    readonly property string unit: tab === "temperature" ? " °C" : tab === "utilization" ? " %" : " RPM"

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(1152) ? 2 : 4
        columnSpacing: theme.gap; rowSpacing: theme.gap
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: "°C"; hot: app.cpuTemp >= 85; detail: app.cpuLoad >= 0 ? "Load " + Math.round(app.cpuLoad) + " %" : "" }
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: "°C"; hot: app.gpuTemp >= 83; detail: app.gpuLoad >= 0 ? "Load " + Math.round(app.gpuLoad) + " %" : "" }
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.drop; label: "Liquid"; value: root.shown(app.liquidTemp); unit: "°C"; hot: app.liquidTemp >= 45; detail: app.liquidTemp > 0 ? "AIO Coolant" : "Not reported" }
        StatCard {
            readonly property bool pump: root.pumps.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: icons.fan; label: pump ? "Pump" : "Fans"
            value: root.speed(pump ? root.pumpRpm : root.fanRpm); unit: "RPM"; detail: pump ? "AIO Pump" : "Case Fans"
        }
    }

    Card {
        id: big
        Layout.fillWidth: true
        implicitHeight: Math.max(px(384), page.room - y - theme.gap - px(159))
        Segmented {
            x: px(15); y: px(15)
            options: [ { text: "Temperature", value: "temperature" }, { text: "Utilization", value: "utilization" }, { text: "Fan Speed", value: "fans" }, { text: "Pump", value: "pump" } ]
            current: page.tab
            onPicked: (v) => page.tab = v
        }
        SpanPicker { id: span; anchors.right: parent.right; anchors.rightMargin: px(15); y: px(20) }
        HistoryChart {
            objectName: "readings"
            anchors.left: parent.left; anchors.right: legend.left; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.margins: px(15); anchors.topMargin: px(77)
            visible: page.lines.length > 0
            minutes: span.minutes; unit: page.unit; clock: true
            ceiling: page.tab === "utilization" ? 100 : 0; zoom: page.tab === "temperature"
            lines: page.lines.map(function(l) { return { key: l.key, color: l.color, dashed: l.dashed, on: page.hidden[l.key] !== true } })
        }
        Column {
            id: legend
            anchors.right: parent.right; anchors.rightMargin: px(26)
            y: px(108)
            width: px(195)
            spacing: px(5)
            Repeater {
                model: page.lines.length
                Item {
                    id: key
                    readonly property var line: page.lines[index] || ({ key: "", name: "", color: theme.accent, dashed: false, value: -1 })
                    readonly property bool on: page.hidden[line.key] !== true
                    width: legend.width; height: px(44)
                    Rectangle {
                        x: px(8); width: px(23); height: px(23); radius: px(5); anchors.verticalCenter: parent.verticalCenter
                        color: key.on ? key.line.color : "transparent"; border.color: key.on ? key.line.color : theme.lineHi
                        Icon { visible: key.on; anchors.centerIn: parent; path: icons.check; size: px(17); stroke: 3; color: key.line.color.hslLightness > 0.55 ? theme.bg0 : "#FFFFFF" }
                    }
                    Text { x: px(44); anchors.verticalCenter: parent.verticalCenter; text: key.line.name + "  (" + (key.line.value >= 0 ? Math.round(key.line.value) + page.unit : "--") + ")"; color: key.on ? theme.text : theme.muted; font.family: theme.body; font.pixelSize: px(17); font.features: { "tnum": 1 } }
                    Clickable { name: (key.on ? "Hide " : "Show ") + key.line.name; round: theme.rSmall; anchors.fill: parent; onClicked: { var h = Object.assign({}, page.hidden); h[key.line.key] = key.on; page.hidden = h } }
                }
            }
        }
        Text {
            visible: page.lines.length === 0
            anchors.centerIn: parent
            text: page.tab === "pump" ? "No pump reports its speed." : "Nothing reports this yet."
            color: theme.text2; font.family: theme.body; font.pixelSize: px(17)
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(922) ? 1 : 3
        columnSpacing: theme.gap; rowSpacing: theme.gap
        Load { title: "CPU Utilization"; value: app.cpuLoad; detail: app.cpuName; series: "cpuLoad" }
        Load { title: "GPU Utilization"; value: app.gpuLoad; detail: app.gpuName; series: "gpuLoad" }
        Load { title: "Memory Usage"; value: root.memoryLoad; detail: app.memoryTotal > 0 ? app.memoryUsed.toFixed(1) + " / " + app.memoryTotal.toFixed(1) + " GB" : ""; series: "memory" }
    }

    /* Each fan on its own */
    Card {
        visible: app.fans.length > 0
        Layout.fillWidth: true
        implicitHeight: fans.implicitHeight + px(82)
        Heading { x: px(20); y: px(18); text: "Every fan" }
        GridLayout {
            id: fans
            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(20)
            y: px(59)
            columns: page.width < px(1152) ? 1 : 2
            columnSpacing: px(51); rowSpacing: 0
            Repeater {
                model: app.fans.length
                RowLayout {
                    readonly property var fan: app.fans[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, percent: -1 })
                    Layout.fillWidth: true; Layout.preferredHeight: px(41)
                    spacing: px(15)
                    Text { Layout.fillWidth: true; text: fan.name; color: theme.text; font.family: theme.body; font.pixelSize: px(18); elide: Text.ElideRight }
                    Text { text: root.peak("fan:" + fan.id, " RPM"); color: theme.muted; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
                    Text { Layout.preferredWidth: px(97); horizontalAlignment: Text.AlignRight; text: fan.hasRpm && fan.rpm >= 0 ? Math.round(fan.rpm) + " RPM" : "--"; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
                    Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: fan.percent >= 0 ? Math.round(fan.percent) + " %" : "--"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17); font.features: { "tnum": 1 } }
                }
            }
        }
    }

    component Load: Card {
        id: load
        property string title
        property real value
        property string detail
        property string series
        Layout.fillWidth: true; Layout.preferredWidth: px(13)
        implicitHeight: px(159)
        Text { x: px(20); y: px(18); text: load.title; color: theme.soft; font.family: theme.body; font.pixelSize: px(17); font.weight: Font.DemiBold }
        Text { x: px(20); y: px(46); text: load.value >= 0 ? Math.round(load.value) + " %" : "--"; color: theme.text; font.family: theme.display; font.pixelSize: px(36); font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
        Text { x: px(20); y: px(113); width: parent.width * 0.42; text: load.detail; color: theme.soft; font.family: theme.body; font.pixelSize: px(17); elide: Text.ElideRight }
        Spark { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: px(20); width: parent.width * 0.46; height: px(77); series: load.series; fill: 0.22 }
    }
}
