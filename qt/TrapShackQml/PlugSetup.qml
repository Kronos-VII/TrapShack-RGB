import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* What is on each motherboard plug, one at a time. A plug can only be sped
   up here, never slowed: it may be the pump. A plug that is skipped stays
   as it is */
Sheet {
    id: setup
    property var ids: []
    property int at: 0
    property string role: ""
    property string cooler: "unknown"
    signal finished()

    readonly property bool done: at >= ids.length
    readonly property var plug: app.fans.find(function(f) { return f.id === setup.ids[setup.at] }) || null
    readonly property bool pump: role === "pump" || role === "aio"
    readonly property var named: app.fans.filter(function(f) { return f.plug && !f.unnamed && f.part })
    readonly property var roles: [
        { role: "fans",     name: "Case Fans",      icon: icons.fan,     text: "Fans that blow air through the case." },
        { role: "radiator", name: "Radiator Fans",  icon: icons.fan,     text: "The fans on your cooler's radiator, or on an air cooler." },
        { role: "pump",     name: "Pump",           icon: icons.cooler,  text: "The pump of a liquid cooler, on a plug of its own." },
        { role: "vrm",      name: "VRM Fan",        icon: icons.cpu,     text: "The small fan in the cooler's block, next to the CPU." },
        { role: "aio",      name: "Whole Cooler",   icon: icons.layers,  text: "Pump and fans together on one cable. It runs by the pump's limits." }
    ]
    readonly property var coolers: [
        { value: "unknown",    text: "Another cooler, or not sure" },
        { value: "arctic",     text: "Arctic Liquid Freezer III" },
        { value: "adjustable", text: "Its maker says the pump can be slowed" }
    ]

    /* only: just this plug */
    function start(only) {
        ids = only ? [only] : app.fans.filter(function(f) { return f.plug }).map(function(f) { return f.id })
        show(0)
        open()
    }
    function show(next) {
        at = next
        role = plug && !plug.unnamed ? plug.role : ""
        cooler = !plug || !pump || plug.unnamed || plug.floor >= 100 ? "unknown" : plug.floor >= 60 ? "adjustable" : "arctic"
    }
    function next() {
        if(role !== "" && plug) app.namePlug(plug.id, role, pump ? cooler : "")
        show(at + 1)
    }

    objectName: "plugSetup"
    panelWidth: px(760)
    title: done ? "All Set" : "What's on This Plug?"
    subtitle: done ? "" : (ids.length > 1 ? "Plug " + (at + 1) + " of " + ids.length + "  ·  " : "") + (plug ? plug.name : "")

    RowLayout {
        visible: !setup.done
        Layout.fillWidth: true
        spacing: px(18)
        FanRotor { implicitWidth: px(44); implicitHeight: px(44); rpm: setup.visible && setup.plug ? setup.plug.rpm : 0; color: theme.text }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: px(2)
            Text { text: setup.plug && setup.plug.hasRpm ? root.speed(setup.plug.rpm) + " RPM" : "Speed not reported"; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontValue; font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Speed it up for five seconds and listen for what gets louder. Nothing is ever slowed down here."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
        }
        Btn { text: "Speed It Up"; icon: icons.target; onClicked: app.identifyFan(setup.plug.id) }
    }

    GridLayout {
        visible: !setup.done
        Layout.fillWidth: true
        columns: 5; columnSpacing: px(10)
        Repeater {
            model: setup.roles
            Item {
                id: tile
                readonly property bool on: setup.role === modelData.role
                Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: px(100)
                Surface { look: tile.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: tm.containsMouse; pressed: tm.pressed }
                Icon { anchors.horizontalCenter: parent.horizontalCenter; y: px(19); path: modelData.icon; size: px(32); stroke: 1.5; color: theme.text }
                Text { anchors.horizontalCenter: parent.horizontalCenter; y: px(63); text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold }
                Clickable { id: tm; name: modelData.name; round: theme.rTile; anchors.fill: parent; onClicked: setup.role = modelData.role }
            }
        }
    }
    Text {
        visible: !setup.done
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: setup.role === "" ? "Not sure? Skip it, and it stays as it is." : setup.roles.find(function(r) { return r.role === setup.role }).text
        color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
    }

    ColumnLayout {
        visible: !setup.done && setup.pump
        Layout.fillWidth: true
        spacing: px(10)
        RowLayout {
            Layout.fillWidth: true
            spacing: px(18)
            Text { text: "Which cooler is it?"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
            Item { Layout.fillWidth: true }
            PickOne { implicitWidth: px(400); implicitHeight: px(42); name: "Which cooler is it?"; options: setup.coolers; value: setup.cooler; onChose: (v) => setup.cooler = v }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: setup.cooler === "arctic" ? "Never below 50 %. Arctic publishes this pump's speed at every setting. Its plug has to be set to PWM in your BIOS, not DC."
                : setup.cooler === "adjustable" ? "Never below 60 %. Choose this only if the manual says the pump's speed can be controlled. Most pumps with a three-pin plug can't be."
                : "The pump then runs at full speed only. Some pumps are damaged or stop when slowed, so TrapShack doesn't guess."
            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
        }
    }

    Text {
        visible: setup.done
        Layout.fillWidth: true; wrapMode: Text.WordWrap; lineHeight: 1.2
        text: setup.named.length === 0 ? (!app.fans.some(function(f) { return f.plug && !f.unnamed }) ? "No plug has a name yet, so they stay as they are." : app.fansEnabled ? "Your fans follow the preset now." : "Your motherboard still runs everything. Turn on Cooling at the top of the page to let TrapShack run your fans.")
            : "Your pump and VRM fan each have a switch under Cooler. Off, your motherboard runs them. TrapShack runs one only when its switch is on."
        color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: px(10)
        Btn { visible: !setup.done && setup.at > 0; text: "Back"; icon: icons.arrowBack; variant: "ghost"; onClicked: setup.show(setup.at - 1) }
        Item { Layout.fillWidth: true }
        Btn { visible: !setup.done; text: setup.ids.length > 1 ? "Skip" : "Cancel"; variant: "ghost"; onClicked: if(setup.ids.length > 1) setup.show(setup.at + 1); else setup.close() }
        Btn { visible: !setup.done; text: setup.ids.length > 1 ? "Next" : "Save"; variant: "primary"; enabled: setup.role !== ""; onClicked: { setup.next(); if(setup.ids.length === 1) setup.close() } }
        Btn { visible: setup.done; text: setup.named.length > 0 ? "Open Cooler" : "Done"; variant: "primary"; onClicked: { if(setup.named.length > 0) setup.finished(); setup.close() } }
    }
}
