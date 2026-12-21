import QtQuick
import QtQuick.Layouts

/* Overview: a glance at the whole PC. The four readings that matter, what is
   connected as it looks right now, the cooling preset, and the temperatures
   over time */
ScrollPage {
    id: page
    objectName: "homePage"

    /* Everything connected, the parts people look for first */
    readonly property var hardware: {
        var out = [], seen = {}, i
        var lit = app.devices.filter(function(d) { return root.pictureOf(d) === "fans" })
        if(root.caseFans.length > 0 || lit.length > 0)
            out.push({ picture: "fans", name: lit.length > 0 ? "RGB Fans" : "Fans",
                       detail: root.caseFans.length > 0 ? root.caseFans.length + (root.caseFans.length === 1 ? " fan" : " fans") : lit[0].leds + " LEDs", open: "fans" })
        /* A cooler, then the display: one of each comes before a second of either */
        for(i = 0; i < Math.max(root.aios.length, root.bars.length); i++) {
            var aio = root.aios[i], bar = root.bars[i]
            if(aio) out.push({ picture: "cooler", name: "AIO Display" + (root.aios.length > 1 ? " " + (i + 1) : ""), detail: "Liquid cooler", made: aio.name, cooler: aio.key, open: "aio" })
            if(bar) out.push({ picture: "panel", name: "Temp Display", detail: root.screenSize(bar), made: bar.name, cooler: bar.key, open: "screens" })
        }
        for(i = 0; i < app.devices.length; i++) {
            var d = app.devices[i], picture = root.pictureOf(d)
            if(seen[picture] || picture === "fans" || (picture === "cooler" && root.aios.length > 0)) continue
            seen[picture] = true
            out.push({ picture: picture, name: d.title, detail: d.leds + (d.leds === 1 ? " LED" : " LEDs"), made: d.name, device: d.index })
        }
        return out
    }
    readonly property int columns: width < 860 ? 2 : width < 1180 ? 3 : width < 1600 ? 4 : 5

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < 900 ? 2 : 4
        columnSpacing: theme.gap; rowSpacing: theme.gap
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: 10
            icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: "°C"; hot: app.cpuTemp >= 85
            detail: app.cpuLoad >= 0 ? "Load " + Math.round(app.cpuLoad) + " %" : ""; series: "cpu"
        }
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: 10
            icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: "°C"; hot: app.gpuTemp >= 83
            detail: app.gpuLoad >= 0 ? "Load " + Math.round(app.gpuLoad) + " %" : ""; series: "gpu"
        }
        StatCard {
            readonly property bool liquid: app.liquidTemp > 0 || root.aios.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: 10
            icon: liquid ? icons.drop : icons.fan; label: liquid ? "Liquid" : "Fans"; hot: app.liquidTemp >= 45
            value: liquid ? root.shown(app.liquidTemp) : root.speed(root.fanRpm); unit: liquid ? "°C" : "RPM"
            detail: liquid ? "AIO Coolant" : "Case fans, average"; series: liquid ? "liquid" : "fans"
        }
        StatCard {
            readonly property bool pump: root.pumps.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: 10
            icon: pump ? icons.fan : icons.gauge; label: pump ? "Pump" : "Memory"
            value: pump ? root.speed(root.pumpRpm) : root.shown(root.memoryLoad); unit: pump ? "RPM" : "%"
            detail: pump ? "AIO Pump" : app.memoryTotal > 0 ? "of " + Math.round(app.memoryTotal) + " GB" : ""; series: pump ? "pump" : "memory"
        }
    }

    Card {
        id: connected
        Layout.fillWidth: true
        implicitHeight: 212
        Heading { id: title; x: 16; y: 14; text: "Connected Hardware" }
        Item {
            anchors.right: parent.right; anchors.rightMargin: 12; y: 8
            width: count.implicitWidth + 16; height: 32
            Row {
                id: count
                anchors.centerIn: parent
                spacing: 8
                Text { text: root.scanShown ? "Looking for devices…" : page.hardware.length + (page.hardware.length === 1 ? " Device" : " Devices"); color: theme.soft; font.family: theme.body; font.pixelSize: 13 }
                Rectangle { visible: page.hardware.length > 0; width: 8; height: 8; radius: 4; anchors.verticalCenter: parent.verticalCenter; color: theme.good }
            }
            Clickable { id: cm; name: "All devices"; round: theme.rSmall; anchors.fill: parent; onClicked: root.go("devices") }
        }
        RowLayout {
            anchors.fill: parent; anchors.margins: 12; anchors.topMargin: 46
            spacing: theme.gap
            Repeater {
                model: Math.min(page.columns, page.hardware.length)
                HardwareCard { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10; part: page.hardware[index] }
            }
        }
        Text {
            visible: page.hardware.length === 0
            anchors.centerIn: parent
            text: root.scanShown ? "Looking for your hardware…" : "Nothing found yet. Open Devices to look again."
            color: theme.text2; font.family: theme.body; font.pixelSize: 13
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < 900 ? 1 : 2
        columnSpacing: theme.gap; rowSpacing: theme.gap
        readonly property real tall: Math.max(288, page.room - y)

        /* The preset, where it puts the fans, and where they are on it now */
        Card {
            id: cooling
            Layout.fillWidth: true; Layout.preferredWidth: 10
            implicitHeight: parent.tall
            /* Your own curves: the first case fan's */
            readonly property var own: app.fanPreset === "custom" ? root.caseFans.find(function(f) { return f.mode === "curve" && f.curve.length > 1 }) : undefined
            readonly property string source: own ? own.source || "cpu" : "cpu"
            readonly property var presets: [{ text: "Silent", value: "quiet" }, { text: "Balanced", value: "balanced" }, { text: "Performance", value: "performance" }, { text: "Full Speed", value: "full" }, { text: "Custom", value: "custom" }]
            readonly property bool works: app.fansProblem === "" && app.fans.length > 0
            Heading { x: 16; y: 14; text: "Cooling Profile" }
            Dropdown {
                anchors.right: parent.right; anchors.rightMargin: 12; y: 8
                implicitWidth: 146; implicitHeight: 32
                enabled: app.fansEnabled && cooling.works; opacity: enabled ? 1 : 0.4
                Accessible.name: "Cooling profile"
                readonly property int at: cooling.presets.findIndex(function(p) { return p.value === app.fanPreset })
                model: cooling.presets
                currentIndex: at
                onActivated: (i) => { app.setFanPreset(cooling.presets[i].value); currentIndex = Qt.binding(function() { return at }) }
            }
            CurveEditor {
                anchors.fill: parent; anchors.margins: 12; anchors.topMargin: 50; anchors.bottomMargin: 58
                points: cooling.own ? cooling.own.curve : ["quiet", "balanced", "performance"].indexOf(app.fanPreset) >= 0 ? app.presetCurve(app.fanPreset, "cpu") : []
                fixed: app.fanPreset === "full" ? 100 : -1
                liquid: cooling.source === "liquid"
                temp: cooling.source === "liquid" ? app.liquidTemp : cooling.source === "gpu" ? app.gpuTemp : cooling.source === "max" ? Math.max(app.cpuTemp, app.gpuTemp) : app.cpuTemp
                percent: cooling.own ? cooling.own.percent : root.fanPercent
                dimmed: !app.fansEnabled || !cooling.works
            }
            Text {
                visible: !app.fansEnabled || !cooling.works
                anchors.centerIn: parent; width: parent.width - 80
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: app.fansProblem !== "" ? app.fansProblem : !cooling.works ? "No fans found yet" : "Fan control is off. Your motherboard runs the fans."
                color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.Medium
            }
            RowLayout {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                id: buttons
                anchors.margins: 12
                spacing: 8
                enabled: app.fansEnabled && cooling.works
                Repeater {
                    model: cooling.presets.filter(function(p) { return p.value !== "full" })
                    /* Custom, once on, opens where the curves are shaped */
                    Choice { Layout.fillWidth: true; Layout.preferredWidth: 10; text: modelData.text; icon: buttons.width >= 420 ? icons.preset(modelData.value) : ""; on: app.fanPreset === modelData.value; onClicked: if(!on) app.setFanPreset(modelData.value); else if(modelData.value === "custom") root.go("fans") }
                }
            }
        }

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 10
            implicitHeight: parent.tall
            Heading { x: 16; y: 14; text: "Temperature History" }
            SpanPicker { id: span; anchors.right: parent.right; anchors.rightMargin: 12; y: 8 }
            HistoryChart {
                anchors.fill: parent; anchors.margins: 12; anchors.topMargin: 50; anchors.bottomMargin: 42
                minutes: span.minutes; ceiling: 100
                lines: root.temperatureLines
            }
            Row {
                anchors.bottom: parent.bottom; anchors.bottomMargin: 14; anchors.horizontalCenter: parent.horizontalCenter
                spacing: 24
                Repeater {
                    model: root.temperatureLines.length
                    Row {
                        readonly property var line: root.temperatureLines[index]
                        visible: line.on
                        spacing: 8
                        Rectangle { width: 10; height: 10; radius: 3; anchors.verticalCenter: parent.verticalCenter; color: parent.line.color }
                        Text { text: parent.line.name; color: theme.soft; font.family: theme.body; font.pixelSize: 13 }
                        Text { text: Math.round(app[parent.line.key + "Temp"]) + " °C"; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                    }
                }
            }
        }
    }
}
