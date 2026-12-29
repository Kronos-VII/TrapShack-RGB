import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TrapShack 1.0

/* Fan & Pump: all fans or one on the left, its curve in the middle, what
   the curve is made of on the right. Presets for all fans work at once; a
   curve or a fixed speed you are still shaping waits for Apply. A cooler's
   pump and VRM fan have their own tab, and each its own switch */
ScrollPage {
    id: page
    objectName: "fansPage"
    spacing: px(13)
    readonly property bool narrow: width < px(1180)
    property string tab: "fans"
    property string selId: ""               /* "": all the fans */
    onTabChanged: { selId = ""; drop() }
    onSelIdChanged: drop()
    /* To another tab or fan; a change that waits is asked about first */
    function turnTo(where, id) {
        if(where === tab && id === selId) return
        leaving.where = where; leaving.id = id
        if(pending) leaving.open(); else leaving.go()
    }

    readonly property bool coolerTab: tab === "cooler"
    readonly property var channels: app.fans.filter(function(f) { return f.part === page.coolerTab })
    readonly property var plugs: app.fans.filter(function(f) { return f.plug })
    property bool later: app.uiSetting("plugs_later", false)       /* naming the plugs was put off */
    readonly property var fan: {
        for(var i = 0; i < channels.length; i++) if(channels[i].id === selId) return channels[i]
        return coolerTab && channels.length > 0 ? channels[0] : null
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
        (fan ? [fan] : root.caseFans).forEach(function(f) {
            /* A curve is on one scale, the liquid's or a chip's: a fan on the other follows this one's source from now on */
            if(draft) app.setFanCurve(f.id, draft, (f.source === "liquid") === (page.source === "liquid") ? f.source : page.source)
            else app.setFanFixed(f.id, Math.round(draftFixed))
        })
        app.toast(draft ? "Curve saved" : "Speed saved")
        holding.restart()
    }
    /* The new shape stays until the fan engine reports it back */
    Timer { id: holding; interval: 1500; onTriggered: page.drop() }

    readonly property string mode: fan ? (fan.mode === "" ? "preset" : fan.mode) : app.fanPreset === "custom" ? "curve" : "preset"
    readonly property string preset: fan && fan.preset ? fan.preset : app.fanPreset
    readonly property var followed: fan ? [fan.source || "cpu"] : root.follows(root.caseFans)
    readonly property bool mixed: followed.length > 1
    /* Liquid curves have a scale of their own: one curve can't be shaped for both */
    readonly property bool twoScales: mixed && followed.indexOf("liquid") >= 0
    readonly property string source: mode === "curve" && lead ? lead.source || "cpu" : root.leading(followed)
    /* A pump or VRM fan by its own switch, a plug once it is named */
    readonly property bool adjustable: app.fansProblem !== "" ? false : part ? fan.on : app.fansEnabled && !(fan !== null && fan.unnamed && !fan.on)
    readonly property bool driverOwned: fan !== null && fan.gpu && fan.cardAuto && mode === "preset"
    readonly property bool handsOff: mode === "auto" || driverOwned || !adjustable
    /* Only what has run on real hardware is called tested */
    readonly property bool untried: part && !(cooler && cooler.support === "verified")
    /* Fan control may be on while every plug still waits for its name */
    readonly property bool active: app.fansEnabled && app.fans.length > 0 && (root.unnamed.length === 0 || app.fans.some(function(f) { return f.on && !f.part }))
    readonly property bool part: fan !== null && fan.part
    readonly property string partName: fan === null ? "" : fan.role === "vrm" ? "VRM fan" : fan.role === "aio" ? "cooler" : "pump"
    readonly property int floor: fan ? fan.floor : 20
    /* A pump nobody can vouch for has one speed: full */
    readonly property bool fullOnly: part && floor >= 100
    /* The cooler this part belongs to; none for one on a motherboard plug */
    readonly property var cooler: part ? root.aios.find(function(c) { return page.fan.id.indexOf(c.key + ":") === 0 }) || null : null
    /* A cooler takes both speeds in one message, so the part that is off is held at a safe one */
    readonly property bool heldAlong: cooler !== null && !fan.on && channels.some(function(f) { return f.on && f.id.indexOf(page.cooler.key + ":") === 0 })

    /* Following the liquid only once a cooler reports it; until then the engine follows the CPU and graphics card */
    readonly property bool onLiquid: source === "liquid" && app.liquidTemp > 0
    readonly property string origin: root.origin(source === "liquid" && !onLiquid ? "max" : source)
    readonly property real temp: root.heat(origin)
    readonly property color tone: root.tone(origin, temp)
    readonly property real percent: fan ? fan.percent : root.fanPercent
    readonly property var points: draft ? draft : mode === "curve" && lead && lead.curve.length > 1 ? lead.curve : presetPoints(source)
    function presetPoints(follows) {
        var key = ["quiet", "balanced", "performance"].indexOf(preset) >= 0 ? preset : "balanced"
        if(part && follows === fan.source && fan.shape.length > 1) return fan.shape
        return app.presetCurve(key, follows).map(function(p) { return { t: p.t, p: Math.max(page.part ? page.floor : 0, p.p) } })
    }
    /* The preset under the mouse, seen over the curve before it is picked. A cooler's own presets are only known once they are on */
    property string looked: ""
    readonly property var ghost: looked === "" || looked === "custom" || looked === tile || part ? [] : looked === "full" ? [{ t: 20, p: 100 }, { t: 60, p: 100 }] : app.presetCurve(looked, source)
    function said(f) { return f.floor >= 100 ? "Full speed" : f.level > 0 ? "Your quiet speed" : root.presetNames[f.preset] || "Balanced" }
    function reading(name, value) { var from = root.origin(value), t = root.heat(from); return { text: name, value: value, aside: t > 0 ? root.shown(t) + " " + root.degree : "", shade: root.tone(from, t) } }
    readonly property var sources: {
        var list = [reading("CPU", "cpu")]
        if(!part) list.push(reading("GPU", "gpu"), reading("Hottest of Both", "max"))
        if(part && fan.role === "vrm" && (app.vrmTemp > 0 || source === "vrm")) list.unshift(reading("VRM", "vrm"))
        if(app.liquidTemp > 0 || source === "liquid") list.push(reading("Liquid", "liquid"))
        if(mixed) list.push({ text: "Mixed", value: "mixed" })
        return list
    }
    function follow(next) {
        if(next === "mixed") return
        (fan ? [fan] : root.caseFans).forEach(function(f) {
            /* An own curve is drawn on one scale: switching to or from the liquid starts it again from that scale's preset */
            if(f.mode === "curve" && (next === "liquid") !== (f.source === "liquid")) app.setFanCurve(f.id, presetPoints(next), next)
            else app.setFanFollow(f.id, next)
        })
        drop()
    }
    /* How it runs. A pump or VRM fan has a preset of its own; any other single fan follows the one for all fans */
    readonly property bool plain: fan !== null && !part
    readonly property var ways: [ { text: plain ? "Follow All Fans" : "Preset", value: "preset" }, { text: "Custom Curve", value: "curve" }, { text: "Fixed Speed", value: "fixed" } ].concat(plain ? [ { text: "Motherboard", value: "auto" } ] : [])
    function choose(v) {
        var shape = points
        drop()
        if(v === "fixed") app.setFanFixed(fan.id, Math.round(fan.fixed))
        else if(v === "curve") app.setFanCurve(fan.id, shape, source)
        else if(part) app.setPartPreset(fan.id, preset)
        else app.setFanMode(fan.id, v)
    }
    /* The tiles. One plain fan gets the preset's shape as a curve of its own, once applied. Full speed for one is a fixed 100 % */
    readonly property string tile: {
        if(draftFixed >= 0) return draftFixed >= 100 ? "full" : ""          /* what waits for Apply comes before what runs now */
        if(plain && !handsOff && (draft !== null || mode === "curve")) return ["quiet", "balanced", "performance"].find(function(k) { return JSON.stringify(shapeOf(points)) === JSON.stringify(shapeOf(app.presetCurve(k, source))) }) || "custom"
        if(fan && mode === "fixed" && fan.fixed >= 100) return "full"
        return mode === "curve" && !plain ? "custom" : mode === "preset" ? preset : ""
    }
    function pickTile(v) {
        if(v === "custom" && fan) { if(mode === "curve") drop(); else choose("curve") }
        else if(plain) { if(v === "full") change(null, 100, false); else change(app.presetCurve(v, source), -1, false) }
        else {
            drop()
            if(!fan) app.setFanPreset(v)
            else if(v === "full") app.setFanFixed(fan.id, 100)
            else app.setPartPreset(fan.id, v)
        }
    }

    /* The lowest and highest speed of the curve. Moving one takes the points beyond it along */
    readonly property bool curved: !handsOff && !fullOnly && !twoScales && (draft !== null || (mode !== "fixed" && preset !== "full") || (mode === "curve" && draftFixed < 0))
    readonly property real least: Math.min.apply(null, points.map(function(p) { return p.p }))
    readonly property real most: Math.max.apply(null, points.map(function(p) { return p.p }))
    function limit(low, high) {
        var was = [least, most]
        change(points.map(function(p, i, all) { return { t: p.t, p: i === all.length - 1 && p.p === was[1] ? high : p.p === was[0] ? low : p.p === was[1] ? high : Math.max(low, Math.min(high, p.p)) } }), -1, false)
    }

    StatRow { columnSpacing: px(15); rowSpacing: page.spacing }

    Card {
        Layout.fillWidth: true
        implicitHeight: px(56)
        Segmented {
            x: px(4); anchors.verticalCenter: parent.verticalCenter; height: px(48); wide: px(page.narrow ? 180 : 246)
            options: [ { text: "Fans", value: "fans", icon: icons.fan }, { text: "Cooler", value: "cooler", icon: icons.cooler } ]; current: page.tab; onPicked: (v) => page.turnTo(v, "")
        }
        RowLayout {
            anchors.right: parent.right; anchors.rightMargin: px(18); anchors.verticalCenter: parent.verticalCenter
            spacing: px(12)
            Text { visible: page.pending && !page.narrow; text: "Not applied yet"; color: theme.warn; font.family: theme.body; font.pixelSize: theme.fontText }
            Btn { visible: page.pending; implicitHeight: px(40); text: "Undo"; tip: "Takes back the last change"; onClicked: page.undo() }
            Btn { visible: page.pending || holding.running; implicitWidth: px(130); implicitHeight: px(40); Layout.rightMargin: px(14); text: holding.running ? "Applied" : "Apply"; icon: icons.check; variant: "primary"; enabled: page.pending && page.adjustable; onClicked: page.apply() }
            Rectangle { width: px(16); height: width; radius: width / 2; color: app.fansProblem !== "" ? theme.warn : page.active ? theme.good : theme.muted }
            Text { text: "Cooling: " + (app.fansProblem !== "" ? "Needs a Look" : page.active ? "Active" : "Motherboard"); color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
            Toggle {
                name: "Fan control"; checked: app.fansEnabled; enabled: app.fansProblem === ""; opacity: enabled ? 1 : 0.4; onToggled: (on) => app.setFansEnabled(on)
                HoverHandler { id: overControl }
                Tip { visible: overControl.hovered; text: (app.fansEnabled ? "TrapShack runs your fans. Off gives them back to the motherboard." : "Your motherboard runs the fans.") + " A pump and a VRM fan have their own switches under Cooler."; width: px(400) }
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
                Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblem; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblem !== "" ? app.fansProblemText : app.fansNote; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
            }
            Btn { visible: text !== ""; text: app.fansAction; variant: "primary"; onClicked: app.fixFans() }
        }
    }

    /* Plugs nobody has named: one could be the pump */
    Card {
        visible: app.fansProblem === "" && root.unnamed.length > 0 && !page.later
        Layout.fillWidth: true
        implicitHeight: invite.implicitHeight + px(28)
        RowLayout {
            id: invite
            anchors.left: parent.left; anchors.right: parent.right; anchors.leftMargin: px(20); anchors.rightMargin: px(18); anchors.verticalCenter: parent.verticalCenter
            spacing: px(15)
            Icon { path: icons.target; size: px(28); stroke: 1.6; color: theme.text }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: px(2)
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: root.unnamed.length === 1 ? "Say what is on one plug" : "Say what is on your " + root.unnamed.length + " plugs"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: root.unnamed.some(function(f) { return f.on }) ? "They run as before. Once you say which one is a pump or a VRM fan, it gets its own safe limits."
                                                                        : "One of them could be a pump, so your motherboard runs them until you do. It takes a minute."
                    color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
                }
            }
            Btn { text: "Later"; variant: "ghost"; onClicked: { app.setUiSetting("plugs_later", true); page.later = true } }
            Btn { text: "Set Up"; variant: "primary"; onClicked: plugSetup.start("") }
        }
    }

    EmptyState {
        readonly property bool asleep: page.coolerTab && root.aios.some(function(c) { return !c.control })
        visible: page.channels.length === 0 && (page.coolerTab || app.fansProblem === "")
        icon: page.coolerTab ? icons.cooler : icons.fan
        title: page.coolerTab ? "No pump or VRM fan yet" : "No fans found yet"
        text: !page.coolerTab ? "Fans show up here once the background service has read them, usually within a few seconds."
            : asleep ? "Switch on TrapShack Control for your cooler on its AIO Display page. Its pump and VRM fan then show up here, both off until you turn them on."
            : page.plugs.length > 0 ? "Say what is on each motherboard plug, and a pump or VRM fan among them shows up here, off until you turn it on."
            : "They show up here when a supported cooler is connected."
        action: asleep ? "Open AIO Display" : page.coolerTab && page.plugs.length > 0 ? "Set Up Plugs" : ""
        onActed: if(asleep) root.go("aio"); else plugSetup.start("")
    }

    GridLayout {
        id: split
        visible: page.channels.length > 0
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 3
        columnSpacing: px(13); rowSpacing: page.spacing
        readonly property real tall: Math.max(px(388), page.narrow ? 0 : page.room - y - 1)

        Card {
            Layout.preferredWidth: px(page.narrow ? 300 : 337); implicitHeight: split.tall
            PanelHead {
                id: listHead
                text: page.coolerTab ? "Cooler" : "Fans"; aside: "(" + page.channels.length + ")"
                Choice { visible: !page.coolerTab && root.caseFans.length > 0; implicitWidth: px(104); implicitHeight: px(36); text: "All Fans"; tip: "Shapes every fan in the case at once. A graphics card's own fans are set one by one"; on: page.fan === null; onClicked: page.turnTo(page.tab, "") }
            }
            ListView {
                id: list
                readonly property real most: (partCard.visible ? partCard.y : plugsRow.visible ? plugsRow.y : parent.height - px(3)) - y - px(8)
                readonly property real spare: most - count * (px(66) + spacing)       /* what its rows leave over */
                x: px(11); y: listHead.height + px(6); width: parent.width - px(20); height: most - (average.visible ? average.height + px(8) : 0)
                clip: true; spacing: px(5)
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinBar { }
                model: page.channels.length
                delegate: FanRow {
                    readonly property var f: page.channels[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, percent: -1, mode: "", gpu: false, cardAuto: false, fixed: 0, part: false, on: false, unnamed: false, role: "" })
                    width: ListView.view.width
                    /* A few fans use the room there is */
                    height: Math.max(implicitHeight, Math.min(px(66), (ListView.view.height + ListView.view.spacing) / Math.max(1, page.channels.length) - ListView.view.spacing))
                    title: f.name
                    detail: f.part && !f.on ? "Off" : f.gpu && f.cardAuto ? "Graphics driver" : f.mode === "curve" ? "Custom curve" : f.mode === "fixed" ? "Fixed at " + Math.round(f.fixed) + " %" : f.mode === "auto" || (f.unnamed && !f.on) ? "Motherboard" : f.part ? page.said(f) : f.gpu ? "Graphics card, preset" : "Follows preset"
                    speed: f.hasRpm && f.rpm >= 0 ? root.speed(f.rpm) + " RPM" : "--"
                    rpm: f.rpm; part: f.percent >= 0 ? f.percent / 100 : -1; pump: f.role === "pump" || f.role === "aio"
                    selected: page.fan !== null && page.fan.id === f.id
                    ticked: selected || (page.fan === null && !f.gpu)
                    onClicked: page.turnTo(page.tab, selected && !page.coolerTab ? "" : f.id)
                }
            }

            /* How fast they were, where the list leaves room */
            Item {
                id: average
                visible: !page.coolerTab && root.caseFans.length > 0 && list.spare >= px(140)
                readonly property var ends: visible && root.history.length > 1 ? root.extremes("fans", root.historyMinutes) : [Infinity, 0]
                readonly property var range: visible ? root.rangeOf("fans", root.historyMinutes, 400) : [0, 1]
                x: px(11); y: list.y + list.most - height; width: parent.width - px(20); height: Math.min(Math.max(px(190), list.spare * 0.6), list.spare - px(8))
                Surface { look: SurfaceArt.Tile }
                Text { x: px(16); y: px(12); text: "Average Speed"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold }
                Text { anchors.right: parent.right; anchors.rightMargin: px(16); y: px(13); text: root.lately; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontTiny }
                Item {
                    id: past
                    anchors.fill: parent; anchors.leftMargin: px(16); anchors.rightMargin: px(16); anchors.topMargin: px(46); anchors.bottomMargin: px(42)
                    Repeater { model: 3; Rectangle { y: Math.round(index * (past.height - 1) / 2); width: past.width; height: 1; color: theme.grid } }
                    PlotLine {
                        anchors.fill: parent
                        color: root.lineColor("fans"); lineWidth: px(2.5); fill: 0.12
                        points: average.visible ? root.series("fans", root.historyMinutes, average.range[0], average.range[1]) : []
                    }
                }
                Text { x: px(16); anchors.bottom: parent.bottom; anchors.bottomMargin: px(12); text: isFinite(average.ends[0]) ? "Low " + root.speed(average.ends[0]) : "Collecting readings…"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontTiny; font.features: { "tnum": 1 } }
                Text { visible: isFinite(average.ends[0]); anchors.right: parent.right; anchors.rightMargin: px(16); anchors.bottom: parent.bottom; anchors.bottomMargin: px(12); text: "High " + root.speed(average.ends[1]) + " RPM"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontTiny; font.features: { "tnum": 1 } }
            }

            /* The switch of the pump or VRM fan chosen above */
            Item {
                id: partCard
                visible: page.part
                x: px(11); width: parent.width - px(20); height: partText.y + partText.implicitHeight + px(14)
                y: (plugsRow.visible ? plugsRow.y : parent.height - px(3)) - height - px(8)
                Surface { look: SurfaceArt.Tile }
                Text { x: px(14); y: px(14); width: partSwitch.x - x - px(8); elide: Text.ElideRight; text: "Run This " + (page.partName === "VRM fan" ? "Fan" : page.partName === "cooler" ? "Cooler" : "Pump"); color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                Toggle {
                    id: partSwitch
                    anchors.right: parent.right; anchors.rightMargin: px(12); y: px(11)
                    objectName: "partSwitch"; name: "Let TrapShack run this " + page.partName
                    checked: page.part && page.fan.on; enabled: page.part && (page.fan.on || !page.fan.unnamed)
                    opacity: enabled ? 1 : 0.4
                    onToggled: (on) => { page.drop(); app.setPartOn(page.fan.id, on) }
                }
                Text {
                    id: partText
                    x: px(14); y: px(48); width: parent.width - px(28); wrapMode: Text.WordWrap
                    text: !page.part ? "" : page.fan.unnamed && !page.fan.on ? "Say which cooler this is first, so its " + page.partName + " gets the right limits."
                        : page.heldAlong ? "Held at a safe speed for the liquid. This cooler takes both speeds in one message, so this one can't be left alone while the other is on."
                        : !page.fan.on ? "Off. " + (page.cooler ? "Your cooler" : "Your motherboard") + " runs it, and TrapShack only reads its speed." + (page.untried ? " Experimental: not tested on this cooler yet." : "")
                        : page.fullOnly ? "Runs at full speed. Nothing says this pump can be slowed safely."
                        : "Never below " + page.floor + " %. Hot liquid, a hot CPU or a stopped pump brings it to full speed."
                    color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall; lineHeight: 1.1
                }
            }
            Item {
                id: plugsRow
                visible: page.plugs.length > 0
                x: px(11); y: parent.height - height - px(11); width: parent.width - px(20); height: px(44)
                Surface { look: SurfaceArt.Tile; hovered: pm.containsMouse; pressed: pm.pressed }
                Icon { x: px(13); anchors.verticalCenter: parent.verticalCenter; path: icons.target; size: px(23); stroke: 1.6; color: theme.text }
                Text { x: px(48); width: parent.width - x - px(36); elide: Text.ElideRight; anchors.verticalCenter: parent.verticalCenter; text: "What's on Each Plug"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold }
                Icon { anchors.right: parent.right; anchors.rightMargin: px(6); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(21); stroke: 1.8; color: theme.text }
                Clickable { id: pm; name: "What's on Each Plug"; round: theme.rTile; anchors.fill: parent; onClicked: plugSetup.start("") }
            }
        }

        Card {
            Layout.fillWidth: true; implicitHeight: split.tall
            PanelHead {
                id: head
                text: page.coolerTab ? "Speed Curve" : "Fan Curve"; aside: "(" + (page.fan ? page.fan.name : "All Fans") + ")"
                PickOne {
                    visible: page.fan !== null
                    implicitWidth: px(page.narrow ? 180 : 207); implicitHeight: px(38)
                    enabled: page.adjustable && !page.fullOnly
                    icon: page.coolerTab ? icons.cooler : icons.fan
                    name: "How it runs"; options: page.ways; value: page.mode
                    onChose: (v) => page.choose(v)
                }
            }
            CurveEditor {
                objectName: "fanCurve"
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: head.bottom; anchors.bottom: now.top
                anchors.leftMargin: px(4); anchors.rightMargin: px(20); anchors.topMargin: px(11); anchors.bottomMargin: px(8)
                points: page.points; ghost: page.ghost
                fixed: page.fullOnly ? 100 : page.draft ? -1 : page.draftFixed >= 0 ? page.draftFixed : page.mode === "fixed" ? Math.max(page.floor, page.fan.fixed) : page.mode === "preset" && page.preset === "full" ? 100 : -1
                liquid: page.source === "liquid"
                editable: !page.handsOff && !page.twoScales && !page.fullOnly
                floor: page.floor; showFloor: page.part && !page.fullOnly && !page.handsOff
                temp: page.mixed || (page.source === "liquid" && !page.onLiquid) ? 0 : page.temp
                percent: page.percent
                dimmed: page.handsOff
                onEdited: (pts) => page.change(pts, -1, dragging)
                onDraggingChanged: page.held = false
            }
            Rectangle {
                visible: runner.visible; anchors.centerIn: runner; width: runner.width + px(32); height: runner.height + px(20)
                radius: theme.rSmall; color: theme.bg2; border.color: theme.lineHi
            }
            Text {
                id: runner
                visible: page.handsOff || page.twoScales
                anchors.horizontalCenter: parent.horizontalCenter; y: px(150); width: Math.min(implicitWidth, parent.width * 0.6)
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: app.fansProblem !== "" ? app.fansProblem : page.driverOwned ? "The graphics card runs this fan on presets" : page.handsOff ? page.heldAlong ? "This " + page.partName + " is held at a safe speed" : page.part ? (page.cooler ? "Your cooler" : "Your motherboard") + " runs this " + page.partName
                    : "Your motherboard runs " + (page.fan ? "this fan" : "the fans")
                    : "These fans follow different temperatures. Pick one on the right, or a single fan, to shape a curve."
                color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium
            }
            RowLayout {
                id: now
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: px(13)
                height: px(65); spacing: px(12)
                Now { icon: page.fan && page.fan.role === "vrm" ? icons.fan : page.coolerTab ? icons.cooler : icons.fan; title: "Current Speed"; value: root.speed(page.fan ? page.fan.rpm : root.fanRpm); unit: "RPM" }
                Now { icon: icons.gauge; title: "Current Duty"; value: page.percent >= 0 ? String(Math.round(page.percent)) : "--"; unit: "%" }
                Now { icon: icons.temp; title: "Current Temp"; value: page.mixed ? "--" : root.shown(page.temp); unit: root.degree; tone: page.mixed ? theme.text : page.tone }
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
                implicitHeight: px(80); Layout.fillHeight: page.narrow
                PickOne {
                    x: px(52); y: px(35); width: parent.width - px(66); height: px(35)
                    enabled: (page.mode === "preset" && page.partName !== "pump" || page.mode === "curve") && !page.fullOnly && !page.handsOff && !(page.fan === null && page.preset === "full")
                    name: "Temperature it follows"
                    options: page.sources; value: page.mixed ? "mixed" : page.source
                    onChose: (v) => page.follow(v)
                }
            }
            Part {
                title: page.mode === "fixed" ? "Fixed Speed" : "Duty Control"; icon: icons.gauge
                implicitHeight: px(110); Layout.fillHeight: page.narrow
                Column {
                    visible: page.mode !== "fixed"
                    x: px(42); y: px(37); width: parent.width - px(56)
                    spacing: px(4)
                    enabled: page.curved; opacity: enabled ? 1 : 0.5
                    Duty { title: "Minimum Duty"; value: Math.round(page.least); least: page.floor; most: Math.round(page.most); tip: "The slowest the curve lets it run"; onAsked: (v) => page.limit(v, Math.max(v, page.most)) }
                    Duty { title: "Maximum Duty"; value: Math.round(page.most); least: Math.round(page.least); tip: "The fastest the curve lets it run"; onAsked: (v) => page.limit(Math.min(v, page.least), v) }
                }
                RowLayout {
                    visible: page.mode === "fixed"
                    x: px(42); y: px(44); width: parent.width - px(56); height: px(44)
                    spacing: px(12)
                    AccentSlider {
                        id: fixedSlider
                        Layout.fillWidth: true
                        enabled: page.adjustable && !page.fullOnly
                        from: page.floor
                        Accessible.name: "Fixed speed"
                        onMoved2: (v) => page.change(null, v, pressed)
                        onPressedChanged: page.held = false
                        Binding on value { when: !fixedSlider.pressed; value: page.draftFixed >= 0 ? page.draftFixed : page.fan ? page.fan.fixed : 50 }
                    }
                    Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: Math.round(fixedSlider.value) + " %"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.features: { "tnum": 1 } }
                }
            }
            Part {
                title: page.coolerTab ? "Presets" : "Fan Presets"; icon: icons.layers
                implicitHeight: px(127); Layout.fillHeight: true
                /* With room for it, each says what it does */
                Flow {
                    id: tiles
                    readonly property bool told: height >= px(245)
                    x: px(11); y: px(42); width: parent.width - px(22); height: parent.height - y - px(11)
                    /* Three over two where there is some height, all in a line where there is none */
                    readonly property bool paired: !told && height >= px(125)
                    readonly property int rows: told ? 5 : paired ? 2 : 1
                    spacing: px(6)
                    enabled: page.adjustable && !page.handsOff && !page.twoScales && !page.fullOnly; opacity: enabled ? 1 : 0.5
                    Repeater {
                        model: [ { value: "quiet", does: "Slower and quieter, a little warmer" }, { value: "balanced", does: "Quiet at rest, faster under load" }, { value: "performance", does: "Faster and cooler, more noise" }, { value: "full", does: "Always 100 %" }, { value: "custom", does: "The curve you draw" } ]
                        Item {
                            id: way
                            readonly property bool on: page.tile === modelData.value
                            readonly property string name: root.presetNames[modelData.value]
                            readonly property int beside: tiles.told ? 1 : !tiles.paired ? 5 : index < 3 ? 3 : 2      /* tiles in its row */
                            width: Math.floor((tiles.width + tiles.spacing) / beside - tiles.spacing); height: Math.floor((tiles.height + tiles.spacing) / tiles.rows - tiles.spacing)
                            Surface { look: way.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: wm.containsMouse; pressed: wm.pressed }
                            Icon { x: tiles.told ? px(16) : (parent.width - width) / 2; y: (parent.height - height) / 2 - (tiles.told ? 0 : px(14)); path: icons.preset(modelData.value); size: px(28); stroke: 1.5; color: theme.text }
                            Text { visible: !tiles.told; anchors.horizontalCenter: parent.horizontalCenter; y: parent.height / 2 + px(5); text: way.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontTiny; font.weight: Font.DemiBold; font.letterSpacing: -0.2 }
                            Column {
                                visible: tiles.told
                                x: px(60); width: parent.width - x - px(8); anchors.verticalCenter: parent.verticalCenter
                                Text { width: parent.width; elide: Text.ElideRight; text: way.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText; font.weight: Font.DemiBold }
                                Text { width: parent.width; elide: Text.ElideRight; text: modelData.does; color: way.on ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                            }
                            Clickable { id: wm; name: way.name; round: theme.rTile; anchors.fill: parent; onContainsMouseChanged: if(containsMouse) page.looked = modelData.value; else if(page.looked === modelData.value) page.looked = ""; onClicked: if(!way.on || (page.part && page.fan.level > 0)) page.pickTile(modelData.value) }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: page.narrow; Layout.preferredWidth: px(13)
                spacing: px(8)
                Link {
                    visible: page.coolerTab
                    title: "Quiet Speed"; icon: icons.leaf; tip: "Find the slowest speed that is quiet enough for you, by ear"
                    enabled: page.adjustable && !page.fullOnly; opacity: enabled ? 1 : 0.5
                    onOpened: quietSpeed.start(page.fan)
                }
                Choice {
                    visible: !page.coolerTab && root.caseFans.length > 1
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
                    text: "Match Speeds"; icon: icons.fan; tip: "Fans of different sizes spin at the same speed, the slowest one's, so they sound like one. Pumps and VRM fans are left alone"
                    enabled: app.fansEnabled && app.fansProblem === ""; on: app.fanSync; onClicked: app.setFanSync(!on)
                }
                Link { title: "Advanced"; icon: icons.settings; onOpened: more.open() }
            }
        }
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
                title: "Find It"; text: "It speeds up for five seconds, so you can hear which one it is."
                Btn { text: "Find"; icon: icons.target; onClicked: app.identifyFan(page.fan.id) }
            }
            SettingRow {
                visible: page.fan !== null && page.fan.plug
                title: "What's on This Plug"; text: page.fan && !page.fan.unnamed ? ({ fans: "Case fans", radiator: "Radiator fans", pump: "Pump", vrm: "VRM fan", aio: "Whole cooler on one cable" })[page.fan.role] || "" : "Not named yet."
                Btn { text: page.fan && !page.fan.unnamed ? "Change" : "Set Up"; onClicked: { var id = page.fan.id; more.close(); plugSetup.start(id) } }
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
                title: "Back to the Preset's Shape"; text: "Starts your curve again from " + (["quiet", "performance"].indexOf(page.preset) >= 0 ? root.presetNames[page.preset] : "Balanced") + ". Nothing changes until you apply it."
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

    Sheet {
        id: leaving
        parent: root
        property string where: "fans"
        property string id: ""
        title: "Apply your change first?"
        subtitle: "You changed " + (page.fan ? page.fan.name : "all fans") + ", and it isn't applied yet."
        function go() { page.tab = where; page.selId = id }
        function discard() { close(); go() }
        RowLayout {
            Layout.fillWidth: true
            Btn { text: "Cancel"; variant: "ghost"; onClicked: leaving.close() }
            Item { Layout.fillWidth: true }
            Btn { text: "Discard"; onClicked: leaving.discard() }
            Btn { text: "Apply"; icon: icons.check; variant: "primary"; enabled: page.adjustable; onClicked: { page.apply(); leaving.discard() } }
        }
    }

    PlugSetup { id: plugSetup; parent: root; onFinished: page.turnTo("cooler", "") }
    QuietSpeed { id: quietSpeed; parent: root }

    component Part: Card {
        id: part
        property string title
        property string icon
        property real signY: px(8)
        Layout.fillWidth: true; Layout.preferredWidth: px(13)       /* two in a row share it evenly */
        Icon { id: badge; x: px(14); y: part.signY; path: part.icon; size: px(28); stroke: 1.5; color: theme.text }
        Text { x: px(55); anchors.verticalCenter: badge.verticalCenter; text: part.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
    }
    component Link: Part {
        id: link
        property string tip: ""
        signal opened()
        Layout.fillHeight: true; implicitHeight: px(47)
        signY: (height - px(28)) / 2
        hovered: lm.containsMouse
        Icon { anchors.right: parent.right; anchors.rightMargin: px(page.coolerTab ? 6 : 13); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(22); stroke: 2; color: theme.text }
        Clickable { id: lm; name: link.title; round: theme.rHero; anchors.fill: parent; onClicked: link.opened() }
        Tip { visible: link.tip !== "" && lm.containsMouse; text: link.tip; width: px(333); delay: 500 }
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
            anchors.verticalCenter: parent.verticalCenter; text: duty.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall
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
        property color tone: theme.text
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
        Surface { look: SurfaceArt.Tile }
        Icon { id: sign; x: px(page.narrow ? 8 : 11); anchors.verticalCenter: parent.verticalCenter; path: reading.icon; size: px(36); stroke: 1.5; color: theme.text }
        Column {
            anchors.left: sign.right; anchors.leftMargin: px(page.narrow ? 8 : 11); anchors.verticalCenter: parent.verticalCenter
            spacing: -px(2)
            Text { text: reading.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall }
            Row {
                spacing: px(7)
                Text { id: v; text: reading.value; color: reading.tone; font.family: theme.display; font.pixelSize: theme.fontValue; font.weight: Font.Bold; font.features: { "tnum": 1 } }
                Text { anchors.baseline: v.baseline; visible: reading.value !== "--"; text: reading.unit; color: reading.tone; font.family: theme.body; font.pixelSize: theme.fontLarge }
            }
        }
    }
}
