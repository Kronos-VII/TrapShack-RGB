import QtQuick
import QtQuick.Layouts

/* AIO coolers and temperature screens: readings, the per-device switch that
   lets TrapShack control one, and what its screen shows */
ScrollPage {
    id: page
    objectName: "screensPage"
    /* Live face previews redraw once a second */
    property int tick: 0
    /* Pictures and GIFs picked but not sent yet: key -> what screens.choose() said */
    property var picks: ({})
    property var confirming: null
    readonly property bool armouryRunning: app.conflicts.some(function(c) { return c.id === "armourycrate" })

    /* Faces wear the app's accent colour (the chosen one, not a flowing scene) */
    Component.onCompleted: { screens.followAccent(app.accent); screens.refresh() }
    Connections { target: app; function onLookChanged() { screens.followAccent(app.accent) } }
    Timer { interval: Qt.application.state === Qt.ApplicationActive ? 1000 : 5000; repeat: true; running: true; onTriggered: { page.tick++; screens.refresh() } }

    function pickFile(key, file, behind) {
        if(!file) return
        var info = screens.choose(key, file, behind)
        if(!info.ok) { app.toast(info.error); return }
        var p = Object.assign({}, picks); p[key] = info; picks = p
    }
    function dropPick(key) { var p = Object.assign({}, picks); delete p[key]; picks = p; screens.forget(key) }
    function sendPick(key) { var p = Object.assign({}, picks); delete p[key]; picks = p; screens.send(key) }

    PageHeader {
        title: "Screens"
        subtitle: screens.cooling && screens.monitor ? "Your cooler, its screen and the screen in your case. Set things up in the preview, then show them."
                : screens.monitor ? "What the screen in your case shows. Set it up in the preview, then show it."
                : "Your cooler and its screen. Set things up in the preview, then show them."
    }

    EmptyState {
        visible: !screens.reachable
        icon: icons.alert
        title: "The background service isn't running"
        text: "Coolers and screens are run by TrapShack's background service, so they keep going with the app closed. Turn it on in Settings."
        action: "Open Settings"
        onActed: root.go("settings")
    }

    EmptyState {
        visible: screens.reachable && screens.coolers.length === 0
        icon: icons.cooler
        title: "No cooler or screen found"
        text: "TrapShack runs the ASUS ROG Ryujin III family and the Turzx 8.8\" screen today. More are on the way. Plugged one in just now? It shows up within 30 seconds."
    }

    /* By count, so each card stays put while its readings update */
    Repeater {
        model: screens.coolers.length
        CoolerCard {
            Layout.fillWidth: true
            cooler: screens.coolers[index]
            pick: page.picks[cooler.key] || null
            tick: page.tick
            armouryRunning: page.armouryRunning
            onAskControl: page.confirming = cooler
            onPauseArmoury: (on) => screens.pauseArmoury(cooler.key, on)
            onChooseFile: (file, behind) => page.pickFile(cooler.key, file, behind)
            onSendPick: page.sendPick(cooler.key)
            onDropPick: page.dropPick(cooler.key)
        }
    }

    /* Switching on an Experimental device: what that means, once */
    Sheet {
        id: confirmSheet
        parent: page.parent ? page.parent : page
        panelWidth: 540
        readonly property bool screenOnly: page.confirming !== null && page.confirming.pump_floor === undefined
        title: screenOnly ? "Let TrapShack run this screen?" : "Let TrapShack control this cooler?"
        subtitle: page.confirming ? page.confirming.name : ""
        onClosed: page.confirming = null
        Connections { target: page; function onConfirmingChanged() { if(page.confirming) confirmSheet.open() } }

        Repeater {
            model: confirmSheet.screenOnly ? [
                "Support for this screen is Experimental: it was written from published protocol notes and has not been confirmed on real hardware yet.",
                "Only one app can use it at a time. Close the TURZX app first, also next to the clock.",
                "Nothing is stored on the screen. Switching off turns it black and frees it for its own app."
            ] : [
                "Support for this cooler is Experimental: it was written from published protocol notes and has not been confirmed on real hardware yet.",
                "The pump never drops below " + (page.confirming ? page.confirming.pump_floor : 20) + "% and the fan in the block never below " + (page.confirming ? page.confirming.fan_floor : 30) + "%.",
                "Switching off puts the screen back to its own display and leaves the pump and fan at a safe speed for the liquid temperature."
            ]
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle { Layout.alignment: Qt.AlignTop; Layout.topMargin: 7; width: 6; height: 6; radius: 3; color: theme.accent }
                Text { Layout.fillWidth: true; text: modelData; wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: 13; lineHeight: 1.2 }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 8
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: confirmSheet.close() }
            Btn {
                text: "Switch on"; variant: "primary"
                onClicked: { if(page.confirming) screens.setControl(page.confirming.key, true); confirmSheet.close() }
            }
        }
    }
}
