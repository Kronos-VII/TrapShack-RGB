import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Overview: the whole PC at a glance, and what is changed most within reach. The
   four readings that matter, what is connected as it looks right now, its
   lights, the cooling preset, and the temperatures over time */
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
    readonly property int connected: Math.max(hardware.length, root.connected)
    property int over: -1
    readonly property var looked: over >= 0 && app.isOn ? app.quickLooks[over] || null : null     /* the look under the mouse: the hardware above shows it before it is picked */
    readonly property int columns: width < px(1000) ? 2 : width < px(1700) ? 3 : 4

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(1152) ? 2 : 4
        columnSpacing: px(18); rowSpacing: px(18)
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: root.degree; celsius: app.cpuTemp
            detail: app.cpuLoad >= 0 ? Math.round(app.cpuLoad) + " % Load" : ""; corner: root.watts(app.cpuPower); series: "cpu"; open: "temps"
        }
        StatCard {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: root.degree; celsius: app.gpuTemp
            detail: app.gpuLoad >= 0 ? Math.round(app.gpuLoad) + " % Load" : ""; corner: root.watts(app.gpuPower); series: "gpu"; open: "temps"
        }
        StatCard {
            readonly property bool liquid: app.liquidTemp > 0 || root.aios.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: liquid ? icons.drop : icons.fan; label: liquid ? "Liquid" : "Fans"; celsius: liquid ? app.liquidTemp : -1
            value: liquid ? root.shown(app.liquidTemp) : root.speed(root.fanRpm); unit: liquid ? root.degree : "RPM"
            detail: liquid ? (app.liquidTemp > 0 ? "AIO Coolant" : "") : root.fanRpm >= 0 ? "Case fans, average" : ""; series: liquid ? "liquid" : "fans"; open: liquid ? "temps" : "fans"
        }
        StatCard {
            readonly property bool pump: root.pumps.length > 0
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            icon: pump ? icons.cooler : icons.gauge; label: pump ? "Pump" : "Memory"
            value: pump ? root.speed(root.pumpRpm) : root.speed(root.memoryLoad); unit: pump ? "RPM" : "%"
            detail: pump ? (root.pumpRpm >= 0 ? "AIO Pump" : "") : app.memoryTotal > 0 ? "of " + Math.round(app.memoryTotal) + " GB" : ""; series: pump ? "pump" : "memory"; open: "temps"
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
                    Text { text: root.scanShown ? "Looking for devices…" : root.quiet ? (root.quiet.pump_floor !== undefined ? root.aioName(root.quiet.key) : root.barName(root.quiet.key)) + " isn't answering" : page.connected + (page.connected === 1 ? " Device" : " Devices"); color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
                    Rectangle { visible: page.hardware.length > 0; width: px(16); height: width; radius: width / 2; anchors.verticalCenter: parent.verticalCenter; color: root.silent > 0 ? theme.warn : theme.good }
                }
                Clickable { name: count.children[0].text; round: theme.rSmall; anchors.fill: parent; onClicked: if(root.quiet) root.openScreen(root.quiet.pump_floor !== undefined ? "aio" : "screens", root.quiet.key); else root.go("devices") }
            }
        }
        RowLayout {
            anchors.fill: parent; anchors.margins: px(16); anchors.topMargin: px(51); anchors.bottomMargin: px(9)
            spacing: px(18)
            Repeater {
                model: Math.min(page.columns, page.hardware.length)
                HardwareCard { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10; part: page.hardware[index]; preview: page.looked }
            }
        }
        NothingFound { visible: page.hardware.length === 0; text: root.scanShown ? "Looking for your hardware…" : "Nothing found yet." }
    }

    /* What the lights do now; a ready-made look is one click */
    Card {
        id: lighting
        Layout.fillWidth: true
        implicitHeight: px(149)
        look: SurfaceArt.PanelLit
        readonly property bool slim: width < px(1000)
        PanelHead {
            text: "Lighting"; aside: page.looked && !root.plays(page.looked) ? "(Preview: " + page.looked.name + ")" : app.isOn ? "(" + app.lookTitle + ")" : "(Off)"; line: false
            Btn { visible: app.isOn; enabled: app.canUndoLook; variant: "ghost"; implicitWidth: px(36); implicitHeight: px(36); icon: icons.undo; iconSize: px(22); tip: "Undo the last lighting change"; onClicked: app.undoLook() }
            Icon { visible: !lighting.slim; path: icons.sun; size: px(26); stroke: 1.5; color: theme.text; opacity: bright.opacity }
            AccentSlider {
                id: bright
                implicitWidth: px(lighting.slim ? 130 : 220); enabled: app.isOn
                value: app.brightness; Accessible.name: "Brightness"
                onMoved2: (v) => app.setBrightness(v)
            }
            Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: app.brightness + " %"; color: theme.text; opacity: bright.opacity; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
            Item { implicitWidth: px(8) }
            Toggle { id: lights; name: "Lights"; checked: app.isOn; onToggled: app.power()
                HoverHandler { id: overLights }
                Tip { visible: overLights.hovered; text: app.isOn ? "Turn every light off. Your look is kept." : "Turn the lights back on"; delay: 400 } }
        }
        RowLayout {
            anchors.fill: parent; anchors.margins: px(16); anchors.topMargin: px(51); anchors.bottomMargin: px(10)
            spacing: px(10)
            Repeater {
                model: Math.min(app.quickLooks.length, Math.max(3, Math.floor((lighting.width - px(32)) / px(142)) - 1))
                EffectTile {
                    readonly property var entry: app.quickLooks[index]
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10
                    effect: entry.effect; title: entry.name; swatch: entry.color; second: entry.second; plainSwatch: entry.uses_color
                    active: root.plays(entry)
                    onClicked: app.applyQuickLook(entry.index)
                    onHoveredChanged: if(hovered) page.over = index; else if(page.over === index) page.over = -1
                }
            }
            Item {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10
                Surface { look: SurfaceArt.Tile; hovered: every.containsMouse }
                Icon { anchors.horizontalCenter: parent.horizontalCenter; y: (parent.height - px(29) - height) / 2 + px(3); path: icons.right; size: px(34); stroke: 1.6; color: theme.text }
                Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: px(9); text: "All Effects"; color: theme.text; font.family: theme.body; font.pixelSize: px(15.5); font.weight: Font.DemiBold; font.letterSpacing: -0.2 }
                Clickable { id: every; name: "All effects"; round: theme.r; anchors.fill: parent; onClicked: root.go("lighting") }
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.width < px(1152) ? 1 : 2
        columnSpacing: px(18); rowSpacing: px(18)
        readonly property real tall: Math.max(px(292), page.room - y)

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
            readonly property var presets: ["quiet", "balanced", "performance", "full", "custom"]
            property string looked: ""          /* the preset under the mouse, seen over the curve before it is picked */
            readonly property bool works: app.fansProblem === "" && app.fans.length > 0
            PanelHead {
                text: "Cooling Preset"
                Icon { visible: root.fanRpm >= 0; path: icons.fan; size: px(26); stroke: 1.5; color: theme.text }
                Text { visible: root.fanRpm >= 0; text: root.speed(root.fanRpm) + " RPM" + (root.fanPercent >= 0 ? "  \u00b7  " + root.fanPercent + " %" : ""); color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
            }
            CurveEditor {
                anchors.fill: parent; anchors.leftMargin: px(20); anchors.rightMargin: px(22); anchors.topMargin: px(61); anchors.bottomMargin: px(63)
                ghost: cooling.looked === "" || cooling.looked === "custom" || cooling.looked === app.fanPreset || dimmed ? [] : cooling.looked === "full" ? [{ t: 20, p: 100 }, { t: 60, p: 100 }] : app.presetCurve(cooling.looked, cooling.source)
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
                anchors.leftMargin: px(20); anchors.rightMargin: px(20); anchors.bottomMargin: px(14)
                spacing: px(10)
                enabled: app.fansEnabled && cooling.works
                Repeater {
                    model: cooling.presets
                    /* Custom, once on, opens where the curves are shaped */
                    Choice { Layout.fillWidth: true; Layout.preferredWidth: base + px(20); text: root.presetNames[modelData]; size: px(17); icon: buttons.width >= px(760) ? icons.preset(modelData) : ""; on: app.fanPreset === modelData; onClicked: if(!on) app.setFanPreset(modelData); else if(modelData === "custom") root.go("fans")
                        onHoveredChanged: if(hovered) cooling.looked = modelData; else if(cooling.looked === modelData) cooling.looked = "" }
                }
            }
        }

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            implicitHeight: parent.tall
            look: SurfaceArt.PanelLit
            id: past
            property var part: null         /* a stretch looked at closely */
            PanelHead { text: "Temperature History"; WholeSpan { visible: past.part !== null; onClicked: past.part = null } SpanPicker { id: span; onMinutesChanged: past.part = null } }
            HistoryChart {
                anchors.fill: parent; anchors.leftMargin: px(20); anchors.rightMargin: px(22); anchors.topMargin: px(61); anchors.bottomMargin: px(63)
                minutes: span.minutes; ceiling: 100
                part: past.part; onLooked: (part) => past.part = part
                lines: root.temperatureLines
            }
            RowLayout {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.leftMargin: px(20); anchors.rightMargin: px(20); anchors.bottomMargin: px(12)
                height: px(44)
                Repeater {
                    model: root.temperatureLines.length
                    Item {
                        readonly property var line: root.temperatureLines[index]
                        visible: line.on
                        Layout.fillWidth: true; Layout.preferredWidth: 10; Layout.fillHeight: true
                        Row {
                            anchors.centerIn: parent
                            spacing: px(10)
                            readonly property real most: { var l = parent.line; return past.part ? root.extremes(l.key, past.part.minutes, past.part.end)[1] : Math.max(l.value, root.extremes(l.key, span.minutes)[1]) }
                            LineKey { anchors.verticalCenter: parent.verticalCenter; line: parent.parent.line }
                            Text { anchors.verticalCenter: parent.verticalCenter; text: parent.parent.line.name + " Peak"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
                            Row {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: px(5)
                                Text { id: degrees; text: root.shown(parent.parent.most); color: root.tone(parent.parent.parent.line.key, parent.parent.most); font.family: theme.display; font.pixelSize: px(25); font.weight: Font.Bold; font.features: { "tnum": 1 } }
                                Text { visible: degrees.text !== "--"; anchors.baseline: degrees.baseline; text: root.degree; color: degrees.color; font.family: theme.body; font.pixelSize: px(21) }
                            }
                        }
                    }
                }
            }
        }
    }
}
