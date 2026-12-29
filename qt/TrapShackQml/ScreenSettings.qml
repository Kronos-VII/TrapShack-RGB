import QtQuick
import QtQuick.Layouts

/* How a screen sits and shows things: these take effect at once, on the
   screen itself. brief: only what fits on the page, the rest is in the sheet */
ColumnLayout {
    id: form
    property var desk
    property bool brief: false
    readonly property var c: desk.cooler || ({})
    Layout.fillWidth: true
    spacing: brief ? px(6) : 0

    RowLayout {
        Layout.fillWidth: true
        Words { Layout.fillWidth: true; text: "Brightness" }
        Words { text: Math.round(light.value) + " %"; font.features: { "tnum": 1 } }
    }
    AccentSlider {
        id: light
        Layout.fillWidth: true; Layout.topMargin: form.brief ? -px(8) : 0; Layout.bottomMargin: form.brief ? 0 : px(8)
        from: 20
        Accessible.name: "Screen brightness"
        onMoved2: lightSend.restart()
        /* Follows the screen, except while it is being dragged */
        Binding on value { when: !light.pressed && !lightSend.running; value: form.c.brightness || 100 }
        Timer { id: lightSend; interval: 200; onTriggered: screens.setScreen(form.desk.key, { brightness: Math.round(light.value) }) }
    }
    Row_ {
        label: "Screen Power"; hint: "Whether the screen stays lit or goes dark when you shut down or the PC sleeps. It comes back on with the PC."
        PickOne { Layout.fillWidth: true; implicitHeight: px(34); font.pixelSize: theme.fontSmall; enabled: form.desk.controlled; name: "Screen power"; options: [ { text: "Always On", value: false }, { text: "Off with PC", value: true } ]; value: form.c.off_with_pc === true; onChose: (v) => screens.setScreen(form.desk.key, { off_with_pc: v }) }
    }
    Row_ {
        label: "Orientation"
        PickOne { Layout.fillWidth: true; implicitHeight: px(34); font.pixelSize: theme.fontSmall; name: "Orientation"; options: [0, 90, 180, 270].map(function(t) { return { text: t + "°" + (t === 0 ? " (Normal)" : ""), value: t } }); value: form.c.turn || 0; onChose: (v) => screens.setScreen(form.desk.key, { turn: v }) }
    }
    Row_ {
        label: "Temperature"
        PickOne { Layout.fillWidth: true; implicitHeight: px(34); font.pixelSize: theme.fontSmall; name: "Temperature unit"; options: [ { text: "Celsius", value: false }, { text: "Fahrenheit", value: true } ]; value: form.c.fahrenheit === true; onChose: (v) => screens.setScreen(form.desk.key, { fahrenheit: v }) }
    }
    Row_ {
        visible: !form.brief
        label: "Clock"
        PickOne { Layout.fillWidth: true; implicitHeight: px(34); font.pixelSize: theme.fontSmall; name: "Clock"; options: [ { text: "24 hours", value: false }, { text: "12 hours", value: true } ]; value: form.c.clock12 === true; onChose: (v) => screens.setScreen(form.desk.key, { clock12: v }) }
    }
    Row_ {
        label: "TrapShack Control"; small: true
        hint: (form.desk.verified ? "Confirmed on real hardware. " : "Experimental: not confirmed on real hardware yet. ") + "Off leaves it to its own app."
        Toggle { name: "TrapShack control"; checked: form.desk.controlled; enabled: form.desk.switchable; opacity: enabled ? 1 : 0.4; onToggled: (on) => form.desk.control(on) }
    }
    /* Two programs setting one cooler */
    Row_ {
        visible: !form.brief && !form.desk.screenOnly
        label: "Pause Armoury Crate"; small: true
        hint: "While TrapShack runs this cooler. Otherwise Armoury Crate can take the screen and pump back. Nothing is disabled: switch this off and its services start again. You may have to open its window yourself."
        Toggle { name: "Pause Armoury Crate while TrapShack runs this cooler"; checked: form.c.pause_armoury === true; enabled: form.desk.controlled; opacity: enabled ? 1 : 0.4; onToggled: (on) => screens.pauseArmoury(form.desk.key, on) }
    }
    Text { visible: !form.brief; Layout.fillWidth: true; Layout.topMargin: px(6); wrapMode: Text.WordWrap; text: form.desk.status + "."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }

    component Words: Text { color: theme.text; font.family: theme.body; font.pixelSize: form.brief ? theme.fontSmall : theme.fontLarge; elide: Text.ElideRight }
    component Row_: RowLayout {
        id: line
        property string label
        property string hint
        property bool small: false          /* a switch: the name gets the room */
        default property alias control: slot.data
        Layout.fillWidth: true; Layout.minimumHeight: form.brief ? px(35) : px(50)
        spacing: px(8)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Words {
                Layout.fillWidth: true
                text: line.label
                HoverHandler { id: over }
                Tip { visible: form.brief && line.hint !== "" && over.hovered; text: line.hint; width: px(358) }
            }
            Text { visible: !form.brief && line.hint !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: line.hint; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        }
        RowLayout { id: slot; Layout.fillWidth: false; Layout.preferredWidth: line.small ? px(56) : form.brief ? px(130) : px(200); Layout.maximumWidth: Layout.preferredWidth }
    }
}
