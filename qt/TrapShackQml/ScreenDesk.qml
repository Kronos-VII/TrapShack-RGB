import QtQuick
import QtQuick.Layouts

/* Working on one cooler's or bar's screen: which one, what is being looked
   at, and what it has. The screen keeps what it has until show() or send().
   Seen only when it asks before an Experimental device is switched on */
Item {
    id: desk
    property var devices: []                /* root.aios or root.bars */
    property string selKey: ""
    readonly property var cooler: devices.find(function(c) { return c.key === desk.selKey }) || devices[0] || null
    readonly property string key: cooler ? cooler.key : ""
    property bool active: false             /* the page is open */
    anchors.fill: parent

    /* Live faces redraw once a second; they wear the app's accent colour */
    property int tick: 0
    property bool live: true                /* off: the readings in the preview stand still */
    property string held: ""                /* those it stands still at */
    onLiveChanged: { tick++; held = live ? "" : root.readings }
    onActiveChanged: if(active) screens.followAccent(app.accent)
    Component.onCompleted: { if(active) screens.followAccent(app.accent); takeWanted() }
    function takeWanted() { if(devices.some(function(c) { return c.key === root.wantedScreen })) { selKey = root.wantedScreen; root.wantedScreen = "" } }
    Connections { target: root; function onWantedScreenChanged() { desk.takeWanted() } }
    Connections { target: app; enabled: desk.active; function onLookChanged() { screens.followAccent(app.accent) } }
    Timer { interval: root.inFront ? 1000 : 5000; repeat: true; running: desk.active && desk.live; onTriggered: desk.tick++ }

    /* What is being looked at: "builtin", "face" or "file", and which face */
    property string want: ""
    property string wantFace: ""
    property string wantBack: ""            /* behind a ready-made face; empty: as it is */
    property bool bare: false               /* your own layout without the picture that is behind it now */
    /* A picture or GIF picked but not sent yet: what screens.choose() said */
    property var pick: null
    property string fit: "cover"
    property real zoom: 1
    onKeyChanged: { settled(); if(pick) pick = null }

    readonly property string mode: !cooler ? "" : cooler.mode === "picture" || cooler.mode === "gif" ? "file" : cooler.mode
    readonly property string tab: pick ? (pick.behind ? "face" : "file") : want || mode
    readonly property string face: wantFace || (cooler && cooler.face) || "temps"
    readonly property string back: wantBack || (cooler && cooler.back) || "wave"
    readonly property bool unsent: screens.revision >= 0 && cooler !== null && screens.unsent(key)
    readonly property bool waiting: cooler !== null && differs()
    function differs() {
        if(pick || tab === "file") return false
        return tab !== mode || (tab === "face" && (face !== cooler.face || (face === "custom" ? unsent || (bare && cooler.behind === true) : back !== cooler.back)))
    }
    function settled() { want = ""; wantFace = ""; wantBack = ""; bare = false }
    /* What was sent and not taken isn't on the screen */
    Connections { target: screens; function onFailed() { if(desk.want === "file" && desk.mode !== "file") desk.settled() } }
    onCoolerChanged: {
        if(bare && cooler && cooler.behind !== true) bare = false
        if(cooler && want !== "" && want === mode && (mode !== "face" || face === cooler.face) && face !== "custom" && (wantBack === "" || wantBack === cooler.back)) settled()
    }
    function look(tab, face) { if(pick) dropPick(); want = tab; wantFace = face }
    function show() {
        if(tab === "builtin") screens.showBuiltIn(key)
        else if(face === "custom") {
            if(bare && cooler.behind) screens.removeBehind(key)
            screens.showLayout(key, app.accent)
        }
        else {
            if(back !== cooler.back) screens.setScreen(key, { back: back })
            screens.showFace(key, face, app.accent)
        }
    }
    /* One button for all of it: the picture on its way, or what is looked at */
    readonly property bool sendable: pick ? (screenUsable || pick.behind === true) && !(pick.gif && screens.preparing >= 0) : waiting && screenUsable
    function apply() { if(pick) sendPick(); else show() }
    readonly property string news: screens.preparing >= 0 ? "Making your GIF fit the screen… " + screens.preparing + " %"
        : blocked !== "" ? blocked : pick || waiting ? "Only a preview until you apply it." : tab === "file" && mode !== "file" ? "On its way to the screen…" : hasScreen ? "This is on the screen now." : ""

    function pickFile(file, behind) {
        if(!file) return
        var info = screens.choose(key, file, behind)
        if(!info.ok) { app.problem(info.error); return }
        fit = "cover"; zoom = 1
        pick = info
    }
    /* The same file, behind the layout or on its own */
    function pickAgain(behind) {
        var was = { fit: fit, zoom: zoom }
        pickFile(String(pick.path), behind)
        fit = was.fit; zoom = was.zoom
        screens.setFit(key, fit); screens.setZoom(key, zoom)
    }
    function dropPick() { pick = null; screens.forget(key) }
    /* It lies behind what is looked at: a ready-made face becomes your own layout first */
    signal layBehind()
    function sendPick() {
        if(pick.behind) layBehind()
        want = pick.behind ? "face" : "file"; wantFace = pick.behind ? "custom" : ""
        var behind = pick.behind
        pick = null; bare = false
        screens.send(key)
        /* What it lies behind goes with it */
        if(behind && screenUsable) screens.showLayout(key, app.accent)
    }

    readonly property bool ready: cooler !== null && cooler.state === "ready"
    readonly property bool controlled: cooler !== null && cooler.control === true
    /* A screen with no pump or fans, like the Turzx */
    readonly property bool screenOnly: cooler !== null && cooler.pump_floor === undefined
    readonly property bool switchable: ready || controlled || (cooler !== null && cooler.state === "standby")
    readonly property bool verified: cooler !== null && cooler.support === "verified"
    readonly property bool hasScreen: cooler !== null && !!cooler.screen
    readonly property bool screenUsable: hasScreen && cooler !== null && cooler.screen.available && ready && controlled
    readonly property bool armouryRunning: app.conflicts.some(function(c) { return c.id === "armourycrate" })
    readonly property string status: !cooler ? ""
                                   : cooler.state === "ready" ? "Firmware " + cooler.firmware
                                   : cooler.state === "standby" ? "Switched off here, so its own app can use it"
                                   : cooler.state === "no_access" && screenOnly ? "Another app is using it. Close the TURZX app, also next to the clock, and TrapShack takes over by itself"
                                   : cooler.state === "no_answer" ? "Not answering"
                                   : cooler.state === "unknown_firmware" ? "Firmware " + cooler.firmware + " is one TrapShack doesn't know, so it only watches"
                                   : "Windows wouldn't let TrapShack open it"
    /* Why nothing can go on the screen yet; empty when it can */
    readonly property string blocked: screenUsable || !cooler ? ""
                                   : screenOnly && controlled ? "The screen works once its own app lets go of it."
                                   : hasScreen && !cooler.screen.available && armouryRunning ? "Armoury Crate is using this screen. Pause it in Display Settings and TrapShack takes over by itself."
                                   : hasScreen && !cooler.screen.available ? "This screen's picture connection isn't available on this PC, so only the pump and VRM fan can be run for now."
                                   : controlled && !ready ? "The screen works once the cooler answers."
                                   : "Set it up here first if you like. It goes on the screen once you switch on TrapShack control."

    /* As you look at it: a screen turned on its side is taller than wide */
    readonly property bool sideways: hasScreen && (cooler.turn || 0) % 180 !== 0
    readonly property int panelWidth: hasScreen ? (sideways ? cooler.screen.height : cooler.screen.width) : 320
    readonly property int panelHeight: hasScreen ? (sideways ? cooler.screen.width : cooler.screen.height) : 240

    function faceSource(name) { return cooler ? root.faceSource(cooler, name, held ? "still" + tick : tick, back, held) : "" }
    /* What the picture of the screen shows; empty when there is nothing to draw */
    readonly property string source: !cooler ? ""
        : pick ? "image://screens/chosen/" + key + "/" + screens.revision
        : tab === "face" ? faceSource(face)
        : tab === "file" && mode === "file" && screens.revision >= 0 && screens.hasShown(key) ? "image://screens/shown/" + key + "/" + screens.revision : ""

    function control(on) { if(on && !verified) confirmSheet.open(); else screens.setControl(key, on) }

    /* Switching on an Experimental device: what that means, once */
    Sheet {
        id: confirmSheet
        panelWidth: px(691)
        title: desk.screenOnly ? "Let TrapShack run this screen?" : "Let TrapShack control this cooler?"
        subtitle: desk.cooler ? desk.cooler.name : ""

        Repeater {
            model: desk.screenOnly ? [
                "Support for this screen is Experimental: it was written from published protocol notes and has not been confirmed on real hardware yet.",
                "Only one app can use it at a time. Close the TURZX app first, also next to the clock.",
                "Nothing is stored on the screen. Switching off turns it black and frees it for its own app."
            ] : [
                "Support for this cooler is Experimental: it was written from published protocol notes and has not been confirmed on real hardware yet.",
                "This is for its screen. The pump and VRM fan stay as they are: each has its own switch in Fan & Pump, under Cooler.",
                "Switching off puts the screen back to its own display. A pump or VRM fan TrapShack ran goes to a safe speed for the liquid temperature."
            ]
            RowLayout {
                Layout.fillWidth: true
                spacing: px(13)
                Rectangle { Layout.alignment: Qt.AlignTop; Layout.topMargin: px(9); implicitWidth: px(8); implicitHeight: px(8); radius: px(4); color: theme.accent }
                Text { Layout.fillWidth: true; text: modelData; wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: px(17); lineHeight: 1.2 }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: px(10)
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: confirmSheet.close() }
            Btn { text: "Switch On"; variant: "primary"; onClicked: { screens.setControl(desk.key, true); confirmSheet.close() } }
        }
    }
}
