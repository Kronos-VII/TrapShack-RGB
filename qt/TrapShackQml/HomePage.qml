import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Overview: a glance at the whole PC. The four readings that matter, what is
   connected as it looks right now, the cooling preset, and the temperatures
   over time */
ScrollPage {
    id: page
    objectName: "homePage"
    spacing: px(18)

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
            if(aio) out.push({ picture: "cooler", name: root.aioName(aio.key), detail: root.plainName(aio.name), made: aio.name, cooler: aio.key, open: "aio" })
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
    /* Every one the Devices page shows, also where a card here stands for several */
    readonly property int connected: Math.max(hardware.length, root.aios.length + root.bars.length + app.devices.length)
    readonly property int columns: width < px(1000) ? 2 : width < px(1700) ? 3 : 4

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(1152) ? 2 : 4
        columnSpacing: px(18); rowSpacing: px(18)
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: "°C"; hot: app.cpuTemp >= 85
            detail: app.cpuLoad >= 0 ? Math.round(app.cpuLoad) + " % Load" : ""; series: "cpu"
        }
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: "°C"; hot: app.gpuTemp >= 83
            detail: app.gpuLoad >= 0 ? Math.round(app.gpuLoad) + " % Load" : ""; series: "gpu"
        }
        StatCard {
            readonly property bool liquid: app.liquidTemp > 0 || root.aios.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: liquid ? icons.drop : icons.fan; label: liquid ? "Liquid" : "Fans"; hot: app.liquidTemp >= 45
            value: liquid ? root.shown(app.liquidTemp) : root.speed(root.fanRpm); unit: liquid ? "°C" : "RPM"
            detail: liquid ? "AIO Coolant" : "Case fans, average"; series: liquid ? "liquid" : "fans"
        }
        StatCard {
            readonly property bool pump: root.pumps.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: pump ? icons.cooler : icons.gauge; label: pump ? "Pump" : "Memory"
            value: pump ? root.speed(root.pumpRpm) : root.shown(root.memoryLoad); unit: pump ? "RPM" : "%"
            detail: pump ? "AIO Pump" : app.memoryTotal > 0 ? "of " + Math.round(app.memoryTotal) + " GB" : ""; series: pump ? "pump" : "memory"
        }
    }

    Card {
        id: connected
        Layout.fillWidth: true
        implicitHeight: px(199)
        PanelHead {
            text: "Connected Hardware"; line: false
            Item {
                implicitWidth: count.implicitWidth + px(20); implicitHeight: px(38)
                Row {
                    id: count
                    anchors.centerIn: parent
                    spacing: px(13)
                    Text { text: root.scanShown ? "Looking for devices…" : page.connected + (page.connected === 1 ? " Device" : " Devices"); color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
                    Rectangle { visible: page.hardware.length > 0; width: px(16); height: width; radius: width / 2; anchors.verticalCenter: parent.verticalCenter; color: root.silent > 0 ? theme.warn : theme.good }
                }
                Clickable { name: "All devices"; round: theme.rSmall; anchors.fill: parent; onClicked: root.go("devices") }
            }
        }
        RowLayout {
            anchors.fill: parent; anchors.margins: px(16); anchors.topMargin: px(51); anchors.bottomMargin: px(9)
            spacing: px(18)
            Repeater {
                model: Math.min(page.columns, page.hardware.length)
                HardwareCard { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10; part: page.hardware[index] }
            }
        }
        Text {
            visible: page.hardware.length === 0
            anchors.centerIn: parent
            text: root.scanShown ? "Looking for your hardware…" : "Nothing found yet. Open Devices to look again."
            color: theme.text2; font.family: theme.body; font.pixelSize: px(17)
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(1152) ? 1 : 2
        columnSpacing: px(18); rowSpacing: px(18)
        readonly property real tall: Math.max(px(299), page.room - y)

        /* The preset, where it puts the fans, and where they are on it now */
        Card {
            id: cooling
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            implicitHeight: parent.tall
            look: SurfaceArt.PanelLit
            /* Your own curves: the first case fan's */
            readonly property var own: app.fanPreset === "custom" ? root.caseFans.find(function(f) { return f.mode === "curve" && f.curve.length > 1 }) : undefined
            readonly property var followed: own ? [own.source || "cpu"] : root.follows(root.caseFans)
            readonly property string source: root.leading(followed)
            readonly property var presets: [{ text: "Silent", value: "quiet" }, { text: "Balanced", value: "balanced" }, { text: "Performance", value: "performance" }, { text: "Full Speed", value: "full" }, { text: "Custom", value: "custom" }]
            readonly property bool works: app.fansProblem === "" && app.fans.length > 0
            PanelHead {
            text: "Cooling Profile"
            Dropdown {
                implicitWidth: px(188); implicitHeight: px(38); icon: icons.preset(app.fanPreset)
                enabled: app.fansEnabled && cooling.works; opacity: enabled ? 1 : 0.4
                Accessible.name: "Cooling profile"
                readonly property int at: cooling.presets.findIndex(function(p) { return p.value === app.fanPreset })
                model: cooling.presets
                currentIndex: at
                onActivated: (i) => { app.setFanPreset(cooling.presets[i].value); currentIndex = Qt.binding(function() { return at }) }
            }
            }
            CurveEditor {
                anchors.fill: parent; anchors.leftMargin: px(20); anchors.rightMargin: px(22); anchors.topMargin: px(61); anchors.bottomMargin: px(63)
                points: cooling.own ? cooling.own.curve : ["quiet", "balanced", "performance"].indexOf(app.fanPreset) >= 0 ? app.presetCurve(app.fanPreset, cooling.source) : []
                fixed: app.fanPreset === "full" ? 100 : -1
                liquid: cooling.source === "liquid"
                temp: cooling.followed.length > 1 ? 0 : root.heat(cooling.source)
                percent: cooling.own ? cooling.own.percent : root.fanPercent
                dimmed: !app.fansEnabled || !cooling.works
            }
            Text {
                visible: !app.fansEnabled || !cooling.works
                anchors.centerIn: parent; width: parent.width - px(102)
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: app.fansProblem !== "" ? app.fansProblem : !cooling.works ? "No fans found yet" : "Fan control is off. Your motherboard runs the fans."
                color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.Medium
            }
            RowLayout {
                id: buttons
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.leftMargin: px(31); anchors.rightMargin: px(19); anchors.bottomMargin: px(14)
                spacing: px(16)
                enabled: app.fansEnabled && cooling.works
                Repeater {
                    model: cooling.presets.filter(function(p) { return p.value !== "full" })
                    /* Custom, once on, opens where the curves are shaped */
                    Choice { Layout.fillWidth: true; Layout.preferredWidth: base + px(34); text: modelData.text; icon: buttons.width >= px(480) ? icons.preset(modelData.value) : ""; on: app.fanPreset === modelData.value; onClicked: if(!on) app.setFanPreset(modelData.value); else if(modelData.value === "custom") root.go("fans") }
                }
            }
        }

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            implicitHeight: parent.tall
            look: SurfaceArt.PanelLit
            PanelHead { text: "Temperature History"; SpanPicker { id: span } }
            HistoryChart {
                anchors.fill: parent; anchors.leftMargin: px(20); anchors.rightMargin: px(22); anchors.topMargin: px(61); anchors.bottomMargin: px(63)
                minutes: span.minutes; ceiling: 100
                lines: root.temperatureLines
            }
            RowLayout {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.leftMargin: px(70); anchors.rightMargin: px(40); anchors.bottomMargin: px(12)
                height: px(44)
                Repeater {
                    model: root.temperatureLines.length
                    Item {
                        readonly property var line: root.temperatureLines[index]
                        visible: line.on
                        Layout.fillWidth: true; Layout.preferredWidth: 10; Layout.fillHeight: true
                        Row {
                            anchors.centerIn: parent
                            spacing: px(12)
                            LineKey { anchors.verticalCenter: parent.verticalCenter; line: parent.parent.line }
                            Text { anchors.verticalCenter: parent.verticalCenter; text: parent.parent.line.name; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
                            Row {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: px(5)
                                Text { id: degrees; text: root.shown(app[parent.parent.parent.line.key + "Temp"]); color: theme.text; font.family: theme.display; font.pixelSize: px(25); font.weight: Font.Bold; font.features: { "tnum": 1 } }
                                Text { visible: degrees.text !== "--"; anchors.baseline: degrees.baseline; text: "°C"; color: theme.text; font.family: theme.body; font.pixelSize: px(21) }
                            }
                        }
                    }
                }
            }
        }
    }
}
