import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Finds a pump's or VRM fan's quiet speed by ear. The fan engine slows it
   in small steps, never below its floor, and stops by itself when anything
   warms up or this closes; here you only listen */
Sheet {
    id: quiet
    property var fan: null
    property bool asked: false              /* started here, so what the engine says is about this time */
    readonly property var now: asked && fan && app.tuning.id === fan.id ? app.tuning : ({})
    readonly property bool running: now.state === "running" || now.state === "lowest"
    readonly property string kind: fan && fan.role === "vrm" ? "fan" : "pump"

    function start(which) { fan = which; asked = false; open() }

    objectName: "quietSpeed"
    panelWidth: px(620)
    title: "Find My Quiet Speed"
    subtitle: fan ? fan.name : ""
    onClosed: if(fan && running) app.findQuiet(fan.id, "stop")

    Text {
        visible: !quiet.running
        Layout.fillWidth: true; wrapMode: Text.WordWrap; lineHeight: 1.2
        text: quiet.now.state !== "ended" ? "The " + quiet.kind + " starts at 80 % and slows a little every few seconds, never below " + (quiet.fan ? quiet.fan.floor : 50) + " %. Tell TrapShack when it is quiet enough for you. It still speeds up by itself when things get hot.\n\nClose games and other heavy apps first."
            : quiet.now.reason === "kept"    ? "Saved. The " + quiet.kind + " now runs at " + quiet.now.percent + " % and speeds up only when it has to."
            : quiet.now.reason === "warm"    ? "Stopped, because your PC is too warm for this right now. The " + quiet.kind + " is back on its own setting. Let it cool down, then try again."
            : quiet.now.reason === "blind"   ? "Stopped, because the CPU's temperature can't be read right now. The " + quiet.kind + " is back on its own setting."
            : quiet.now.reason === "pump"    ? "Stopped, because the " + quiet.kind + " reads 0 RPM. Check that it is spinning before you use a lower speed."
            : "Nothing was changed. The " + quiet.kind + " is back on its own setting."
        color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge
    }

    ColumnLayout {
        visible: quiet.running
        Layout.fillWidth: true
        spacing: px(12)
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: px(8)
            Text { id: big; text: quiet.fan ? Math.round(quiet.now.percent || 0) : ""; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontTitle * 1.7; font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: big.baseline; text: "%"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontValue }
        }
        Track { Layout.fillWidth: true; Layout.preferredHeight: px(7); part: (quiet.now.percent || 0) / 100 }
        Text {
            Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            text: quiet.now.state === "lowest" ? "This is as slow as it safely goes. Keep it?" : "Listen. It slows down in small steps."
            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: px(10)
        Item { Layout.fillWidth: true }
        Btn { text: quiet.running ? "Stop" : "Close"; variant: "ghost"; onClicked: quiet.close() }
        Btn { visible: !quiet.running && quiet.now.reason !== "kept"; text: quiet.now.state === "ended" ? "Try Again" : "Start"; variant: "primary"; onClicked: { quiet.asked = true; app.findQuiet(quiet.fan.id, "start") } }
        Btn { visible: quiet.running; text: "Quiet Enough"; icon: icons.check; variant: "primary"; onClicked: app.findQuiet(quiet.fan.id, "keep") }
    }
}
