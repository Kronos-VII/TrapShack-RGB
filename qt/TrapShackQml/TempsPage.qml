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
        columns: page.width < 900 ? 2 : 4
        columnSpacing: theme.gap; rowSpacing: theme.gap
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: "°C"; hot: app.cpuTemp >= 85; detail: app.cpuLoad >= 0 ? "Load " + Math.round(app.cpuLoad) + " %" : "" }
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: "°C"; hot: app.gpuTemp >= 83; detail: app.gpuLoad >= 0 ? "Load " + Math.round(app.gpuLoad) + " %" : "" }
        StatCard { Layout.fillWidth: true; Layout.preferredWidth: 10; icon: icons.drop; label: "Liquid"; value: root.shown(app.liquidTemp); unit: "°C"; hot: app.liquidTemp >= 45; detail: app.liquidTemp > 0 ? "AIO Coolant" : "Not reported" }
        StatCard {
            readonly property bool pump: root.pumps.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: 10
            icon: icons.fan; label: pump ? "Pump" : "Fans"
            value: root.speed(pump ? root.pumpRpm : root.fanRpm); unit: "RPM"; detail: pump ? "AIO Pump" : "Case Fans"
        }
    }

    Card {
        id: big
        Layout.fillWidth: true
        implicitHeight: Math.max(300, page.room - y - theme.gap - 124)
        Segmented {
            x: 12; y: 12
            options: [ { text: "Temperature", value: "temperature" }, { text: "Utilization", value: "utilization" }, { text: "Fan Speed", value: "fans" }, { text: "Pump", value: "pump" } ]
            current: page.tab
            onPicked: (v) => page.tab = v
        }
        SpanPicker { id: span; anchors.right: parent.right; anchors.rightMargin: 12; y: 16 }
        HistoryChart {
            objectName: "readings"
            anchors.left: parent.left; anchors.right: legend.left; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.margins: 12; anchors.topMargin: 60
            visible: page.lines.length > 0
            minutes: span.minutes; unit: page.unit; clock: true
            ceiling: page.tab === "utilization" ? 100 : 0; zoom: page.tab === "temperature"
            lines: page.lines.map(function(l) { return { key: l.key, color: l.color, dashed: l.dashed, on: page.hidden[l.key] !== true } })
        }
        Column {
            id: legend
            anchors.right: parent.right; anchors.rightMargin: 20
            y: 84
            width: 152
            spacing: 4
            Repeater {
                model: page.lines.length
                Item {
                    id: key
                    readonly property var line: page.lines[index] || ({ key: "", name: "", color: theme.accent, dashed: false, value: -1 })
                    readonly property bool on: page.hidden[line.key] !== true
                    width: legend.width; height: 34
                    Rectangle {
                        x: 6; width: 18; height: 18; radius: 4; anchors.verticalCenter: parent.verticalCenter
                        color: key.on ? key.line.color : "transparent"; border.color: key.on ? key.line.color : theme.lineHi
                        Icon { visible: key.on; anchors.centerIn: parent; path: icons.check; size: 13; stroke: 3; color: key.line.color.hslLightness > 0.55 ? theme.bg0 : "#FFFFFF" }
                    }
                    Text { x: 34; anchors.verticalCenter: parent.verticalCenter; text: key.line.name + "  (" + (key.line.value >= 0 ? Math.round(key.line.value) + page.unit : "--") + ")"; color: key.on ? theme.text : theme.muted; font.family: theme.body; font.pixelSize: 13; font.features: { "tnum": 1 } }
                    Clickable { name: (key.on ? "Hide " : "Show ") + key.line.name; round: theme.rSmall; anchors.fill: parent; onClicked: { var h = Object.assign({}, page.hidden); h[key.line.key] = key.on; page.hidden = h } }
                }
            }
        }
        Text {
            visible: page.lines.length === 0
            anchors.centerIn: parent
            text: page.tab === "pump" ? "No pump reports its speed." : "Nothing reports this yet."
            color: theme.text2; font.family: theme.body; font.pixelSize: 13
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < 720 ? 1 : 3
        columnSpacing: theme.gap; rowSpacing: theme.gap
        Load { title: "CPU Utilization"; value: app.cpuLoad; detail: app.cpuName; series: "cpuLoad" }
        Load { title: "GPU Utilization"; value: app.gpuLoad; detail: app.gpuName; series: "gpuLoad" }
        Load { title: "Memory Usage"; value: root.memoryLoad; detail: app.memoryTotal > 0 ? app.memoryUsed.toFixed(1) + " / " + app.memoryTotal.toFixed(1) + " GB" : ""; series: "memory" }
    }

    /* Each fan on its own */
    Card {
        visible: app.fans.length > 0
        Layout.fillWidth: true
        implicitHeight: fans.implicitHeight + 64
        Heading { x: 16; y: 14; text: "Every fan" }
        GridLayout {
            id: fans
            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 16
            y: 46
            columns: page.width < 900 ? 1 : 2
            columnSpacing: 40; rowSpacing: 0
            Repeater {
                model: app.fans.length
                RowLayout {
                    readonly property var fan: app.fans[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, percent: -1 })
                    Layout.fillWidth: true; Layout.preferredHeight: 32
                    spacing: 12
                    Text { Layout.fillWidth: true; text: fan.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; elide: Text.ElideRight }
                    Text { text: root.peak("fan:" + fan.id, " RPM"); color: theme.muted; font.family: theme.body; font.pixelSize: 12; font.features: { "tnum": 1 } }
                    Text { Layout.preferredWidth: 76; horizontalAlignment: Text.AlignRight; text: fan.hasRpm && fan.rpm >= 0 ? Math.round(fan.rpm) + " RPM" : "--"; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.features: { "tnum": 1 } }
                    Text { Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight; text: fan.percent >= 0 ? Math.round(fan.percent) + " %" : "--"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; font.features: { "tnum": 1 } }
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
        Layout.fillWidth: true; Layout.preferredWidth: 10
        implicitHeight: 124
        Text { x: 16; y: 14; text: load.title; color: theme.soft; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
        Text { x: 16; y: 36; text: load.value >= 0 ? Math.round(load.value) + " %" : "--"; color: theme.text; font.family: theme.display; font.pixelSize: 28; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
        Text { x: 16; y: 88; width: parent.width * 0.42; text: load.detail; color: theme.soft; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight }
        Spark { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 16; width: parent.width * 0.46; height: 60; series: load.series; fill: 0.22 }
    }
}
