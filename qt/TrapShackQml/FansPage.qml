import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Fan & Pump: pick all fans or one on the left, shape how it runs on the
   right. Presets work at once; a curve or a fixed speed you are still
   shaping waits for Apply */
ScrollPage {
    id: page
    objectName: "fansPage"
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
    readonly property var sources: {
        var list = [{ text: "CPU Temperature", value: "cpu" }, { text: "GPU Temperature", value: "gpu" }, { text: "Hottest of Both", value: "max" }]
        if(app.liquidTemp > 0 || source === "liquid") list.push({ text: "Liquid Temperature", value: "liquid" })
        if(mixed) list.push({ text: "Mixed", value: "mixed" })
        return list
    }
    readonly property int sourceIndex: Math.max(0, sources.findIndex(function(s) { return s.value === (page.mixed ? "mixed" : page.source) }))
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
    function choose(v) {
        var shape = points
        drop()
        if(!fan) app.setFanPreset(v)
        else if(v === "fixed") app.setFanFixed(fan.id, Math.round(fan.fixed))
        else if(v === "curve") app.setFanMode(fan.id, v, shape)
        else if(v === "preset" || v === "auto") app.setFanMode(fan.id, v, [])
        else app.setCoolerPreset(coolerKey, v)
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: px(15)
        Segmented { wide: px(205); options: [ { text: "Fan Control", value: "fans" }, { text: "Pump Control", value: "pump" } ]; current: page.tab; onPicked: (v) => page.tab = v }
        Item { Layout.fillWidth: true }
        Text { text: app.fansEnabled ? "TrapShack runs your fans" : "Your motherboard runs the fans"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
        Toggle { name: "Fan control"; checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on) }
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

    RowLayout {
        id: split
        visible: page.channels.length > 0
        Layout.fillWidth: true
        spacing: theme.gap
        readonly property real tall: Math.max(px(538), list.implicitHeight + px(31), page.room - y - theme.gap - px(113))

        Card {
            Layout.preferredWidth: page.width < px(1152) ? px(289) : px(338)
            implicitHeight: split.tall
            ColumnLayout {
                id: list
                readonly property bool roomy: page.channels.length <= 3
                anchors.fill: parent; anchors.margins: px(10)
                spacing: 2
                Heading { Layout.leftMargin: px(10); Layout.topMargin: px(10); Layout.bottomMargin: px(13); text: page.pumpTab ? "Pumps" : "Fan Channels" }
                FanRow {
                    visible: !page.pumpTab
                    Layout.fillWidth: true
                    title: "All Fans"; detail: root.caseFans.length + (root.caseFans.length === 1 ? " fan" : " fans")
                    rpm: root.fanRpm; roomy: list.roomy
                    selected: page.fan === null
                    onClicked: page.selId = ""
                }
                Repeater {
                    model: page.channels.length
                    FanRow {
                        readonly property var f: page.channels[index] || ({ id: "", name: "", rpm: -1, hasRpm: false, mode: "", gpu: false, cardAuto: false, fixed: 0 })
                        Layout.fillWidth: true
                        title: f.name
                        detail: f.gpu && f.cardAuto ? "Graphics driver" : f.mode === "curve" ? "Own curve" : f.mode === "fixed" ? "Fixed at " + Math.round(f.fixed) + " %" : f.mode === "auto" ? "Motherboard" : "Preset"
                        speed: f.hasRpm && f.rpm >= 0 ? Math.round(f.rpm) + " RPM" : ""
                        rpm: f.rpm; pump: f.pump === true; roomy: list.roomy
                        selected: page.fan !== null && page.fan.id === f.id
                        onClicked: page.selId = f.id
                    }
                }
                Item { Layout.fillHeight: true }
                RowLayout {
                    visible: !page.pumpTab && root.caseFans.length > 1
                    Layout.fillWidth: true; Layout.leftMargin: px(10); Layout.rightMargin: px(5); Layout.bottomMargin: px(5)
                    Text {
                        Layout.fillWidth: true; text: "Match fan speeds"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17); elide: Text.ElideRight
                        HoverHandler { id: over }
                        Tip { visible: over.hovered; text: "Slows faster fans to the slowest, so they sound like one" }
                    }
                    Toggle { name: "Match fan speeds"; enabled: app.fansEnabled; opacity: enabled ? 1 : 0.4; checked: app.fanSync; onToggled: (on) => app.setFanSync(on) }
                }
            }
        }

        Card {
            id: shape
            Layout.fillWidth: true
            implicitHeight: split.tall
            property bool renaming: false
            Connections { target: page; function onSelIdChanged() { shape.renaming = false } }

            RowLayout {
                id: head
                anchors.left: parent.left; anchors.right: parent.right; anchors.leftMargin: px(20); anchors.rightMargin: px(20)
                y: px(10); height: px(46)
                spacing: px(5)
                Slashes { visible: !shape.renaming; size: px(14) }
                Text {
                    visible: !shape.renaming
                    Layout.leftMargin: px(5); Layout.maximumWidth: px(333)
                    text: page.fan ? page.fan.name : "Fan Curve"
                    color: theme.text; font.family: theme.body; font.pixelSize: px(21); font.weight: Font.DemiBold; elide: Text.ElideRight
                }
                Field {
                    id: nameField
                    visible: shape.renaming
                    Layout.preferredWidth: px(307)
                    maximumLength: 40
                    placeholderText: page.fan ? page.fan.autoName : ""
                    Accessible.name: "Fan name. Empty gives its own name back"
                    onVisibleChanged: if(visible) { text = page.fan ? page.fan.name : ""; forceActiveFocus(); selectAll() }
                    onAccepted: { if(page.fan) app.renameFan(page.fan.id, text); shape.renaming = false }
                    onActiveFocusChanged: if(!activeFocus && visible) shape.renaming = false
                    Keys.onEscapePressed: shape.renaming = false
                }
                Small { visible: page.fan !== null && !shape.renaming; icon: icons.edit; tip: "Rename"; onClicked: shape.renaming = true }
                Small { visible: page.fan !== null; icon: icons.target; tip: "Find it: its speed changes for a moment"; onClicked: app.identifyFan(page.fan.id) }
                Small { visible: page.fan !== null && page.channels.length > 1; icon: icons.up; tip: "Move up the list"; onClicked: app.moveFan(page.fan.id, -1) }
                Small { visible: page.fan !== null && page.channels.length > 1; icon: icons.chevron; tip: "Move down the list"; onClicked: app.moveFan(page.fan.id, 1) }
                Item { Layout.fillWidth: true }
                Dropdown {
                    visible: page.mode === "preset" || page.mode === "curve"
                    enabled: !page.handsOff && !(page.fan === null && page.preset === "full"); opacity: enabled ? 1 : 0.4
                    implicitWidth: px(264)
                    Accessible.name: "Temperature it follows"
                    model: page.sources
                    currentIndex: page.sourceIndex
                    onActivated: (i) => { page.follow(page.sources[i].value); currentIndex = Qt.binding(function() { return page.sourceIndex }) }
                }
            }

            CurveEditor {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: head.bottom; anchors.bottom: fixedRow.visible ? fixedRow.top : choices.top
                anchors.margins: px(20); anchors.topMargin: px(15)
                points: page.points
                fixed: page.draftFixed >= 0 ? page.draftFixed : page.mode === "fixed" ? page.fan.fixed : page.mode === "preset" && page.preset === "full" ? 100 : -1
                liquid: page.source === "liquid"
                editable: !page.handsOff && !page.twoScales
                temp: page.mixed || (page.source === "liquid" && !page.onLiquid) ? 0 : page.temp
                percent: page.percent
                dimmed: page.handsOff
                onEdited: (pts) => page.change(pts, -1, true)
                onDraggingChanged: page.held = false
            }
            Text {
                visible: page.handsOff
                anchors.centerIn: parent
                text: page.driverOwned ? "The graphics card runs this fan on presets" : "Your motherboard runs " + (page.fan ? "this " + (page.pumpTab ? "pump" : "fan") : "the fans")
                color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.Medium
            }

            Text {
                visible: page.twoScales && !page.handsOff
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: head.bottom; anchors.leftMargin: px(110); anchors.rightMargin: parent.width * 0.42; anchors.topMargin: px(31)
                wrapMode: Text.WordWrap
                text: "These fans follow different temperatures. Pick one above, or a single fan, to shape a curve."
                color: theme.text2; font.family: theme.body; font.pixelSize: px(17)
            }

            RowLayout {
                id: fixedRow
                visible: page.mode === "fixed"
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: choices.top; anchors.margins: px(26); anchors.bottomMargin: px(15)
                spacing: px(18)
                Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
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

            /* All fans, and a cooler's pump and fan: a preset. Any other fan: who runs it */
            RowLayout {
                id: choices
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: px(20)
                spacing: px(10)
                enabled: page.adjustable
                readonly property bool presets: page.fan === null || page.coolerKey !== ""
                Repeater {
                    model: page.fan === null ? [ { t: "Silent", v: "quiet" }, { t: "Balanced", v: "balanced" }, { t: "Performance", v: "performance" }, { t: "Full Speed", v: "full" }, { t: "Custom", v: "custom" } ]
                         : choices.presets   ? [ { t: "Silent", v: "quiet" }, { t: "Balanced", v: "balanced" }, { t: "Performance", v: "performance" }, { t: "Own curve", v: "curve" }, { t: "Fixed", v: "fixed" } ]
                         : [ { t: "Follow preset", v: "preset" }, { t: "Own curve", v: "curve" }, { t: "Fixed", v: "fixed" }, { t: "Motherboard", v: "auto" } ]
                    Choice {
                        Layout.fillWidth: true; Layout.preferredWidth: px(13)
                        text: modelData.t; icon: choices.presets && choices.width >= px(717) ? icons.preset(modelData.v) : ""
                        on: page.fan === null ? app.fanPreset === modelData.v : page.mode === modelData.v || (choices.presets && page.mode === "preset" && page.preset === modelData.v)
                        onClicked: if(!on) page.choose(modelData.v)
                    }
                }
            }
        }
    }

    /* Where it is now */
    Card {
        visible: page.channels.length > 0
        Layout.fillWidth: true
        implicitHeight: px(113)
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: px(31); anchors.rightMargin: px(26)
            spacing: 0
            Now { icon: icons.fan; title: "Current Speed"; value: root.speed(page.fan ? page.fan.rpm : root.fanRpm); unit: "RPM" }
            Now { icon: icons.bars; divided: true; title: "Current Duty"; value: page.percent >= 0 ? String(Math.round(page.percent)) : "--"; unit: "%" }
            Now { visible: page.width > (page.strayed ? 900 : 760); divided: true; icon: icons.temp; title: "Source"; value: page.handsOff ? "--" : page.mode === "fixed" ? "Fixed speed" : (page.sources[page.sourceIndex] || page.sources[0]).text.replace("Temperature", "Temp").replace(" of Both", "") }
            Text { visible: page.pending && page.width > px(1408); Layout.rightMargin: px(15); text: "Not applied yet"; color: theme.warn; font.family: theme.body; font.pixelSize: px(17) }
            Btn { visible: page.strayed; Layout.rightMargin: px(5); text: "Back to preset"; tip: "Gives your curve the shape of " + (page.preset === "quiet" ? "Silent" : page.preset === "performance" ? "Performance" : "Balanced") + ". Nothing changes until you apply it"; variant: "ghost"; onClicked: page.change(page.presetShape, -1, false) }
            Btn { visible: page.pending; Layout.rightMargin: px(10); text: "Undo"; tip: "Takes back the last change"; variant: "ghost"; onClicked: page.undo() }
            Btn { implicitWidth: px(164); implicitHeight: px(51); text: holding.running ? "Applied" : "Apply"; variant: "primary"; enabled: page.pending; onClicked: page.apply() }
        }
    }

    component Small: Btn { variant: "ghost"; implicitHeight: px(38); implicitWidth: px(38) }
    component Now: RowLayout {
        id: now
        property string icon
        property string title
        property string value
        property string unit
        property bool divided: false        /* a line before it */
        Layout.fillWidth: true; Layout.preferredWidth: px(13)
        spacing: px(18)
        Rectangle { visible: now.divided; implicitWidth: 1; implicitHeight: px(56); Layout.rightMargin: px(10); color: theme.line }
        Item {
            implicitWidth: px(56); implicitHeight: px(56)
            Surface { look: SurfaceArt.Tile; radius: px(28) }
            Icon { anchors.centerIn: parent; path: now.icon; size: px(31); stroke: 1.5; color: theme.text }
        }
        Column {
            Layout.fillWidth: true
            spacing: 1
            Text { text: now.title; color: theme.soft; font.family: theme.body; font.pixelSize: px(17) }
            Row {
                spacing: px(6)
                Text { id: v; text: now.value; color: theme.text; font.family: theme.display; font.pixelSize: px(26); font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                Text { anchors.baseline: v.baseline; visible: now.value !== "--"; text: now.unit; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
            }
        }
    }
}
