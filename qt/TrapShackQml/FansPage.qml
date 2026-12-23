import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TrapShack 1.0

/* Fan & Pump: all fans or one on the left, its curve in the middle, what
   the curve is made of on the right. Presets for all fans work at once; a
   curve or a fixed speed you are still shaping waits for Apply */
ScrollPage {
    id: page
    objectName: "fansPage"
    spacing: px(13)
    readonly property bool narrow: width < px(1180)
    property string tab: "fans"
    property string selId: ""               /* "": all the fans */
    onTabChanged: { selId = ""; drop() }
    onSelIdChanged: drop()

    readonly property bool pumpTab: tab === "pump"
    readonly property var channels: app.fans.filter(function(f) { return f.pump === page.pumpTab })
    readonly property var fan: {
        for(var i = 0; i < channels.length; i++) if(channels[i].id === selId) return channels[i]
        return pumpTab && channels.length > 0 ? channels[0] : null
    }
    /* With all fans chosen, the first one's own curve stands for them */
    readonly property var lead: fan || root.caseFans.find(function(f) { return f.mode === "curve" }) || null

    /* What is being shaped but not applied yet */
    property var draft: null                /* a curve */
    property real draftFixed: -1
    readonly property bool pending: (draft !== null || draftFixed >= 0) && !holding.running
    property var steps: []                  /* the shapes before this one, for Undo */
    property bool held: false               /* the drag going on has its step already */
    function drop() { draft = null; draftFixed = -1; steps = []; held = false; holding.stop() }
    function change(curve, speed, dragging) {
        if(holding.running) drop()
        if(!held) steps = steps.concat([{ draft: draft, fixed: draftFixed }])
        held = dragging
        draft = curve; draftFixed = speed
    }
    function undo() {
        var last = steps[steps.length - 1]
        steps = steps.slice(0, -1); held = false
        draft = last.draft; draftFixed = last.fixed
    }
    /* A curve of your own that has left its preset's shape */
    readonly property var presetShape: presetPoints(source)
    readonly property bool strayed: mode === "curve" && !handsOff && !twoScales && JSON.stringify(shapeOf(points)) !== JSON.stringify(shapeOf(presetShape))
    function shapeOf(curve) { return curve.map(function(p) { return [Math.round(p.t), Math.round(p.p)] }) }
    function apply() {
        var ids = fan ? [fan.id] : root.caseFans.map(function(f) { return f.id })
        /* A curve is on one scale, the liquid's or a chip's: a fan on the other follows this one's source from now on */
        if(draft && !fan) root.caseFans.forEach(function(f) { if((f.source === "liquid") !== (page.source === "liquid")) app.setFanFollow(f.id, page.source) })
        for(var i = 0; i < ids.length; i++) { if(draft) app.setFanCurve(ids[i], draft); else app.setFanFixed(ids[i], Math.round(draftFixed)) }
        holding.restart()
    }
    /* The new shape stays until the fan engine reports it back */
    Timer { id: holding; interval: 1500; onTriggered: page.drop() }

    readonly property string mode: fan ? (fan.mode === "" ? "preset" : fan.mode) : app.fanPreset === "custom" ? "curve" : "preset"
    readonly property string preset: fan && fan.preset ? fan.preset : app.fanPreset
    /* The temperatures the shown fans follow, each once. Fans at a fixed speed follow none */
    readonly property var followed: {
        var list = fan ? [fan] : root.caseFans.filter(function(f) { return f.mode !== "fixed" && f.mode !== "auto" }), out = []
        for(var i = 0; i < list.length; i++) { var s = list[i].source || "cpu"; if(out.indexOf(s) < 0) out.push(s) }
        return out
    }
    readonly property bool mixed: followed.length > 1
    /* Liquid curves have a scale of their own: one curve can't be shaped for both */
    readonly property bool twoScales: mixed && followed.indexOf("liquid") >= 0
    readonly property string source: mode === "curve" && lead ? lead.source || "cpu" : mixed ? followed.find(function(s) { return s !== "liquid" }) : followed.length > 0 ? followed[0] : "cpu"
    /* A cooler on the AIO Display page runs with fan control off too */
    readonly property bool adjustable: app.fansEnabled || (fan !== null && fan.ownSwitch === true)
    readonly property bool driverOwned: fan !== null && fan.gpu && fan.cardAuto && mode === "preset"
    readonly property bool handsOff: mode === "auto" || driverOwned || !adjustable
    /* The cooler this pump or block fan belongs to, whose parts share a preset */
    readonly property string coolerKey: {
        var own = fan ? root.aios.find(function(c) { return page.fan.id.indexOf(c.key + ":") === 0 }) : undefined
        return own ? own.key : ""
    }

    /* Following the liquid only once a cooler reports it; until then the engine follows the CPU and graphics card */
    readonly property bool onLiquid: source === "liquid" && app.liquidTemp > 0
    readonly property real temp: onLiquid ? app.liquidTemp : source === "gpu" ? app.gpuTemp : source === "max" || source === "liquid" ? Math.max(app.cpuTemp, app.gpuTemp) : app.cpuTemp
    readonly property real percent: fan ? fan.percent : root.fanPercent
    readonly property var points: draft ? draft : mode === "curve" && lead && lead.curve.length > 1 ? lead.curve : presetPoints(source)
    function presetPoints(follows) {
        var key = ["quiet", "balanced", "performance"].indexOf(preset) >= 0 ? preset : "balanced"
        return app.presetCurve(key, fan && fan.pump && follows === "liquid" ? "pump" : follows)
    }
    function degrees(t) { return t > 0 ? "  (" + Math.round(t) + " °C)" : "" }
    readonly property var sources: {
        var list = [{ text: "CPU" + degrees(app.cpuTemp), value: "cpu" }, { text: "GPU" + degrees(app.gpuTemp), value: "gpu" }, { text: "Hottest of Both" + degrees(Math.max(app.cpuTemp, app.gpuTemp)), value: "max" }]
        if(app.liquidTemp > 0 || source === "liquid") list.push({ text: "Liquid" + degrees(app.liquidTemp), value: "liquid" })
        if(mixed) list.push({ text: "Mixed", value: "mixed" })
        return list
    }
    function follow(next) {
        if(next === "mixed") return
        var list = fan ? [fan] : root.caseFans
        for(var i = 0; i < list.length; i++) {
            app.setFanFollow(list[i].id, next)
            /* An own curve is drawn on one scale: switching to or from the liquid starts it again from that scale's preset */
            if(list[i].mode === "curve" && (next === "liquid") !== (list[i].source === "liquid")) app.setFanMode(list[i].id, "curve", presetPoints(next))
        }
        drop()
    }
    /* How it runs. A cooler's parts share a preset; any other single fan follows the one for all fans */
    readonly property bool plain: fan !== null && coolerKey === ""
    readonly property var ways: fan === null ? [ { text: "Silent", value: "quiet" }, { text: "Balanced", value: "balanced" }, { text: "Performance", value: "performance" }, { text: "Full Speed", value: "full" }, { text: "Custom Curve", value: "custom" } ]
        : plain ? [ { text: "Follow Preset", value: "preset" }, { text: "Custom Curve", value: "curve" }, { text: "Fixed Speed", value: "fixed" }, { text: "Motherboard", value: "auto" } ]
        : [ { text: "Silent", value: "quiet" }, { text: "Balanced", value: "balanced" }, { text: "Performance", value: "performance" }, { text: "Custom Curve", value: "curve" }, { text: "Fixed Speed", value: "fixed" } ]
    readonly property string way: fan === null ? app.fanPreset : plain || mode !== "preset" ? mode : preset
    function choose(v) {
        var shape = points
        drop()
        if(!fan) app.setFanPreset(v)
        else if(v === "fixed") app.setFanFixed(fan.id, Math.round(fan.fixed))
        else if(v === "curve") app.setFanMode(fan.id, v, shape)
        else if(v === "preset" || v === "auto") app.setFanMode(fan.id, v, [])
        else app.setCoolerPreset(coolerKey, v)
    }
    /* The four tiles. One plain fan gets the preset's shape as a curve of its own, once applied */
    readonly property string tile: {
        if(plain && !handsOff && (draft !== null || mode === "curve")) return ["quiet", "balanced", "performance"].find(function(k) { return JSON.stringify(shapeOf(points)) === JSON.stringify(shapeOf(app.presetCurve(k, source))) }) || "custom"
        if(plain) return mode === "preset" ? preset : ""
        return way === "curve" ? "custom" : way
    }
    function pickTile(v) {
        if(v === "custom") { if(tile !== "custom" && mode !== "curve") choose(fan ? "curve" : "custom") }
        else if(plain) change(app.presetCurve(v, source), -1, false)
        else choose(v)
    }

    /* The lowest and highest speed of the curve. Moving one takes the points beyond it along */
    readonly property bool curved: !handsOff && !twoScales && (draft !== null || (mode !== "fixed" && preset !== "full") || (mode === "curve" && draftFixed < 0))
    readonly property real least: Math.min.apply(null, points.map(function(p) { return p.p }))
    readonly property real most: Math.max.apply(null, points.map(function(p) { return p.p }))
    function limit(low, high) {
        var was = [least, most]
        change(points.map(function(p, i, all) { return { t: p.t, p: i === all.length - 1 && p.p === was[1] ? high : p.p === was[0] ? low : p.p === was[1] ? high : Math.max(low, Math.min(high, p.p)) } }), -1, false)
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 4
        columnSpacing: px(15); rowSpacing: page.spacing
        Stat { icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: "°C"; hot: app.cpuTemp >= 85; detail: app.cpuLoad >= 0 ? Math.round(app.cpuLoad) + " % Load" : ""; series: "cpu" }
        Stat { icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: "°C"; hot: app.gpuTemp >= 83; detail: app.gpuLoad >= 0 ? Math.round(app.gpuLoad) + " % Load" : ""; series: "gpu" }
        Stat { icon: icons.drop; label: "Liquid"; value: root.shown(app.liquidTemp); unit: "°C"; hot: app.liquidTemp >= 45; detail: app.liquidTemp > 0 ? "AIO Coolant" : "Not reported"; series: "liquid" }
        Stat {
            readonly property bool pump: root.pumps.length > 0
            icon: icons.fan; label: pump ? "Pump" : "Fans"; value: root.speed(pump ? root.pumpRpm : root.fanRpm); unit: "RPM"; detail: pump ? "AIO Pump" : "Average"; series: pump ? "pump" : "fans"
        }
    }

    Card {
        Layout.fillWidth: true
        implicitHeight: px(56)
        Segmented {
            x: px(4); anchors.verticalCenter: parent.verticalCenter; height: px(48); wide: px(page.narrow ? 180 : 246)
            options: [ { text: "Fans", value: "fans", icon: icons.fan }, { text: "Pump", value: "pump", icon: icons.cooler } ]; current: page.tab; onPicked: (v) => page.tab = v
        }
        RowLayout {
            anchors.right: parent.right; anchors.rightMargin: px(18); anchors.verticalCenter: parent.verticalCenter
            spacing: px(12)
            Text { visible: page.pending && !page.narrow; text: "Not applied yet"; color: theme.warn; font.family: theme.body; font.pixelSize: px(17) }
            Btn { visible: page.pending; implicitHeight: px(40); text: "Undo"; tip: "Takes back the last change"; onClicked: page.undo() }
            Btn { visible: page.pending || holding.running; implicitWidth: px(130); implicitHeight: px(40); Layout.rightMargin: px(14); text: holding.running ? "Applied" : "Apply"; icon: icons.check; variant: "primary"; enabled: page.pending; onClicked: page.apply() }
            Rectangle { width: px(16); height: width; radius: width / 2; color: app.fansProblem !== "" ? theme.warn : app.fansEnabled ? theme.good : theme.muted }
            Text { text: "Cooling: " + (app.fansProblem !== "" ? "Needs a look" : app.fansEnabled ? "Active" : "Motherboard"); color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
            Toggle {
                name: "Fan control"; checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on)
                HoverHandler { id: overControl }
                Tip { visible: overControl.hovered; text: app.fansEnabled ? "TrapShack runs your fans. Off gives them back to the motherboard" : "Your motherboard runs the fans" }
            }
        }
    }

    /* A problem, or something worth knowing */
    Card {
        visible: app.fansProblem !== "" || app.fansNote !== ""
        Layout.fillWidth: true
        implicitHeight: note.implicitHeight + px(36)
        edge: Qt.alpha(theme.warn, 0.4)
        RowLayout {
            id: note
            anchors.left: parent.left; anchors.right: parent.right; anchors.leftMargin: px(20); anchors.rightMargin: px(20); y: px(18)
            spacing: px(15)
            Icon { Layout.alignment: Qt.AlignTop; path: icons.alert; size: px(23); color: theme.warn }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: px(4)
                Text { visible: app.fansProblem !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblem; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.DemiBold }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblem !== "" ? app.fansProblemText : app.fansNote; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
            }
        }
    }

    EmptyState {
        visible: page.channels.length === 0
        icon: page.pumpTab ? icons.cooler : icons.fan
        title: page.pumpTab ? "No pump found" : "No fans found yet"
        text: page.pumpTab ? "A pump shows up here when a supported cooler is connected, or when one is plugged into a pump header on your motherboard."
                           : "Fans show up here once the background service has read them, usually within a few seconds."
    }

    GridLayout {
        id: split
        visible: page.channels.length > 0
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 3
        columnSpacing: px(13); rowSpacing: page.spacing
        readonly property real tall: Math.max(px(388), page.narrow ? 0 : page.room - y - page.spacing - px(82) - 1)

        Card {
            Layout.preferredWidth: px(page.narrow ? 300 : 337); implicitHeight: split.tall
            PanelHead {
                id: listHead
                text: page.pumpTab ? "Pumps" : "Fan Channels"; size: px(21)
                Text { text: page.channels.length + (page.narrow ? "" : page.pumpTab ? " found" : page.channels.length === 1 ? " fan" : " fans"); color: theme.text; font.family: theme.body; font.pixelSize: px(16) }
                Rectangle { width: px(13); height: width; radius: width / 2; color: app.fansProblem !== "" ? theme.warn : theme.good }
            }
            ListView {
                x: px(11); y: listHead.height + px(6); width: parent.width - px(20); height: parent.height - y - px(8)
                clip: true; spacing: px(5)
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinBar { }
                model: page.channels.length
                delegate: FanRow {
                    readonly property var f: page.channels[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, mode: "", gpu: false, cardAuto: false, fixed: 0 })
                    width: ListView.view.width
                    title: f.name
                    detail: f.gpu && f.cardAuto ? "Graphics driver" : f.mode === "curve" ? "Custom curve" : f.mode === "fixed" ? "Fixed at " + Math.round(f.fixed) + " %" : f.mode === "auto" ? "Motherboard" : f.gpu ? "Graphics card, preset" : "Follows preset"
                    speed: f.hasRpm && f.rpm >= 0 ? root.speed(f.rpm) + " RPM" : "--"
                    rpm: f.rpm; pump: f.pump === true
                    selected: page.fan !== null && page.fan.id === f.id
                    ticked: selected || (page.fan === null && !f.gpu)
                    onClicked: page.selId = selected && !page.pumpTab ? "" : f.id
                }
            }
        }

        Card {
            Layout.fillWidth: true; implicitHeight: split.tall
            PanelHead {
                id: head
                text: page.pumpTab ? "Pump Curve" : "Fan Curve"; aside: "(" + (page.fan ? page.fan.name : "All Fans") + ")"; size: px(21)
                PickOne {
                    implicitWidth: px(page.narrow ? 180 : 207); implicitHeight: px(38)
                    enabled: page.adjustable
                    icon: page.pumpTab ? icons.cooler : icons.fan
                    name: "How it runs"; options: page.ways; value: page.way
                    onChose: (v) => page.choose(v)
                }
            }
            CurveEditor {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: head.bottom; anchors.bottom: now.top
                anchors.leftMargin: px(4); anchors.rightMargin: px(20); anchors.topMargin: px(11); anchors.bottomMargin: px(8)
                points: page.points
                fixed: page.draft ? -1 : page.draftFixed >= 0 ? page.draftFixed : page.mode === "fixed" ? page.fan.fixed : page.mode === "preset" && page.preset === "full" ? 100 : -1
                liquid: page.source === "liquid"
                editable: !page.handsOff && !page.twoScales
                temp: page.mixed || (page.source === "liquid" && !page.onLiquid) ? 0 : page.temp
                percent: page.percent
                dimmed: page.handsOff
                onEdited: (pts) => page.change(pts, -1, true)
                onDraggingChanged: page.held = false
            }
            Text {
                visible: page.handsOff || page.twoScales
                anchors.horizontalCenter: parent.horizontalCenter; y: px(150); width: Math.min(implicitWidth, parent.width * 0.6)
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: page.driverOwned ? "The graphics card runs this fan on presets" : page.handsOff ? "Your motherboard runs " + (page.fan ? "this " + (page.pumpTab ? "pump" : "fan") : "the fans")
                    : "These fans follow different temperatures. Pick one on the right, or a single fan, to shape a curve."
                color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.Medium
            }
            RowLayout {
                id: now
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: px(13)
                height: px(65); spacing: px(12)
                Now { icon: page.pumpTab ? icons.cooler : icons.fan; title: "Current Speed"; value: root.speed(page.fan ? page.fan.rpm : root.fanRpm); unit: "RPM" }
                Now { icon: icons.gauge; title: "Current Duty"; value: page.percent >= 0 ? String(Math.round(page.percent)) : "--"; unit: "%" }
                Now { icon: icons.temp; title: "Current Temp"; value: page.mixed ? "--" : root.shown(page.temp); unit: "°C" }
            }
        }

        GridLayout {
            Layout.fillWidth: page.narrow; Layout.preferredWidth: px(400); Layout.columnSpan: page.narrow ? 2 : 1
            Layout.alignment: Qt.AlignTop
            Layout.preferredHeight: page.narrow ? implicitHeight : split.tall
            columns: page.narrow ? 2 : 1
            columnSpacing: px(13); rowSpacing: px(8)

            Part {
                title: "Temperature Source"; icon: icons.temp
                implicitHeight: px(80); Layout.fillHeight: true
                PickOne {
                    x: px(52); y: px(35); width: parent.width - px(66); height: px(35)
                    enabled: (page.mode === "preset" || page.mode === "curve") && !page.handsOff && !(page.fan === null && page.preset === "full")
                    name: "Temperature it follows"
                    options: page.sources; value: page.mixed ? "mixed" : page.source
                    onChose: (v) => page.follow(v)
                }
            }
            Part {
                title: page.mode === "fixed" ? "Fixed Speed" : "Duty Control"; icon: icons.gauge
                implicitHeight: px(110); Layout.fillHeight: true
                Column {
                    visible: page.mode !== "fixed"
                    x: px(42); y: px(37); width: parent.width - px(56)
                    spacing: px(4)
                    enabled: page.curved; opacity: enabled ? 1 : 0.5
                    Duty { title: "Minimum Duty"; value: Math.round(page.least); most: Math.round(page.most); tip: "The slowest the curve lets it run"; onAsked: (v) => page.limit(v, Math.max(v, page.most)) }
                    Duty { title: "Maximum Duty"; value: Math.round(page.most); least: Math.round(page.least); tip: "The fastest the curve lets it run"; onAsked: (v) => page.limit(Math.min(v, page.least), v) }
                }
                RowLayout {
                    visible: page.mode === "fixed"
                    x: px(42); y: px(44); width: parent.width - px(56); height: px(44)
                    spacing: px(12)
                    AccentSlider {
                        id: fixedSlider
                        Layout.fillWidth: true
                        enabled: page.adjustable
                        Accessible.name: "Fixed speed"
                        onMoved2: (v) => page.change(null, v, pressed)
                        onPressedChanged: page.held = false
                        Binding on value { when: !fixedSlider.pressed; value: page.draftFixed >= 0 ? page.draftFixed : page.fan ? page.fan.fixed : 50 }
                    }
                    Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: Math.round(fixedSlider.value) + " %"; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
                }
            }
            Part {
                title: page.pumpTab ? "Pump Presets" : "Fan Presets"; icon: icons.layers
                implicitHeight: px(121); Layout.fillHeight: true
                RowLayout {
                    x: px(15); y: px(36); width: parent.width - px(20); height: parent.height - y - px(11)
                    spacing: px(7)
                    enabled: page.adjustable && !page.handsOff && !page.twoScales; opacity: enabled ? 1 : 0.5
                    Repeater {
                        model: [ { t: "Silent", v: "quiet" }, { t: "Balanced", v: "balanced" }, { t: "Performance", v: "performance" }, { t: "Custom", v: "custom" } ]
                        Item {
                            id: way
                            readonly property bool on: page.tile === modelData.v
                            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
                            Surface { look: way.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: wm.containsMouse; pressed: wm.pressed }
                            Icon { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height / 2 - px(28); path: icons.preset(modelData.v); size: px(28); stroke: 1.5; color: theme.text }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height / 2 + px(5); text: modelData.t; color: theme.text; font.family: theme.body; font.pixelSize: px(12.8); font.weight: Font.DemiBold; font.letterSpacing: -0.2 }
                            Clickable { id: wm; name: modelData.t; round: theme.rTile; anchors.fill: parent; onClicked: if(!way.on) page.pickTile(modelData.v) }
                        }
                    }
                }
            }
            Part {
                title: "Advanced"; icon: icons.settings
                implicitHeight: px(47); Layout.fillHeight: page.narrow
                hovered: am.containsMouse
                Icon { anchors.right: parent.right; anchors.rightMargin: px(13); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(22); stroke: 2; color: theme.text }
                Clickable { id: am; name: "Advanced"; round: theme.rHero; anchors.fill: parent; onClicked: more.open() }
            }
        }
    }

    /* What a change goes to, and the profile it is kept in */
    Card {
        visible: page.channels.length > 0
        Layout.fillWidth: true
        implicitHeight: px(82)
        BarTitle { id: to; x: px(20); anchors.verticalCenter: parent.verticalCenter; icon: icons.layers; text: "Apply To" }
        Row {
            anchors.left: to.right; anchors.leftMargin: px(19); anchors.verticalCenter: parent.verticalCenter
            spacing: px(12)
            Choice { anchors.verticalCenter: parent.verticalCenter; width: px(130); text: page.pumpTab ? "This Pump" : "Selected Fan"; on: page.fan !== null; onClicked: if(!page.fan) page.selId = page.channels[0].id }
            Choice { anchors.verticalCenter: parent.verticalCenter; visible: !page.pumpTab; width: px(108); text: "All Fans"; tip: "Every fan in the case. A graphics card's own fans are set one by one"; on: page.fan === null; onClicked: page.selId = "" }
            Rectangle { visible: sync.visible; width: 1; height: px(52); color: Qt.rgba(1, 1, 1, 0.14); anchors.verticalCenter: parent.verticalCenter }
            Choice { id: sync; anchors.verticalCenter: parent.verticalCenter; visible: !page.pumpTab && root.caseFans.length > 1; width: px(146); text: "Sync All"; icon: icons.refresh; tip: "Slows faster fans to the slowest, so they sound like one"; enabled: app.fansEnabled; on: app.fanSync; onClicked: app.setFanSync(!on) }
        }
        ProfileTools { anchors.right: parent.right; anchors.rightMargin: px(20); anchors.verticalCenter: parent.verticalCenter; title: "Cooling Profile"; wide: !page.narrow }
    }

    Sheet {
        id: more
        parent: root
        objectName: "fansMore"
        title: "Advanced"
        subtitle: page.fan ? page.fan.name : "All Fans"
        panelWidth: px(700)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            SettingRow {
                visible: page.fan !== null
                title: "Name"; text: "Leave it empty for its own name."
                Field {
                    id: newName
                    implicitWidth: px(260); maximumLength: 40
                    placeholderText: page.fan ? page.fan.autoName : ""
                    Accessible.name: "Fan name"
                    Binding on text { when: !newName.activeFocus; value: page.fan ? page.fan.name : "" }
                    onEditingFinished: if(page.fan && text !== page.fan.name) app.renameFan(page.fan.id, text)
                }
            }
            SettingRow {
                visible: page.fan !== null
                title: "Find It"; text: "Its speed changes for a moment, so you can hear which one it is."
                Btn { text: "Find"; icon: icons.target; onClicked: app.identifyFan(page.fan.id) }
            }
            SettingRow {
                visible: page.fan !== null && page.channels.length > 1
                title: "Place in the List"; text: "Moves it up or down among the others."
                Row {
                    spacing: px(8)
                    Btn { icon: icons.up; tip: "Move up"; onClicked: app.moveFan(page.fan.id, -1) }
                    Btn { icon: icons.chevron; tip: "Move down"; onClicked: app.moveFan(page.fan.id, 1) }
                }
            }
            SettingRow {
                title: "Back to the preset's shape"; text: "Starts your curve again from " + (page.preset === "quiet" ? "Silent" : page.preset === "performance" ? "Performance" : "Balanced") + ". Nothing changes until you apply it."
                enabled: page.strayed; opacity: enabled ? 1 : 0.4
                Btn { text: "Start Again"; onClicked: { page.change(page.presetShape, -1, false); more.close() } }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Done"; variant: "primary"; onClicked: more.close() }
        }
    }

    component Stat: StatCard { Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: px(100) }
    component Part: Card {
        id: part
        property string title
        property string icon
        Layout.fillWidth: true
        Icon { x: px(14); y: px(8); path: part.icon; size: px(28); stroke: 1.5; color: theme.text }
        Text { x: px(55); y: px(9); text: part.title; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.DemiBold }
    }
    component Duty: Item {
        id: duty
        property string title
        property string tip
        property int value
        property int least: 0
        property int most: 100
        signal asked(int v)
        width: parent.width; height: px(31)
        Text {
            anchors.verticalCenter: parent.verticalCenter; text: duty.title; color: theme.text; font.family: theme.body; font.pixelSize: px(16)
            HoverHandler { id: over }
            Tip { visible: over.hovered; text: duty.tip }
        }
        Stepper { anchors.right: parent.right; width: px(118); height: px(30); name: duty.title; value: duty.value; from: duty.least; to: duty.most; unit: " %"; onPicked: (v) => duty.asked(v) }
    }
    component Now: Item {
        id: reading
        property string icon
        property string title
        property string value
        property string unit
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
        Surface { look: SurfaceArt.Tile }
        Icon { id: sign; x: px(page.narrow ? 8 : 15); anchors.verticalCenter: parent.verticalCenter; path: reading.icon; size: px(36); stroke: 1.5; color: theme.text }
        Column {
            anchors.left: sign.right; anchors.leftMargin: px(page.narrow ? 8 : 16); anchors.verticalCenter: parent.verticalCenter
            spacing: -px(2)
            Text { text: reading.title; color: theme.text; font.family: theme.body; font.pixelSize: px(15.5) }
            Row {
                spacing: px(7)
                Text { id: v; text: reading.value; color: theme.text; font.family: theme.display; font.pixelSize: px(24); font.weight: Font.Bold; font.features: { "tnum": 1 } }
                Text { anchors.baseline: v.baseline; visible: reading.value !== "--"; text: reading.unit; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
            }
        }
    }
}
