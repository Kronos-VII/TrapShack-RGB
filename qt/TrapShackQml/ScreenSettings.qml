import QtQuick
import QtQuick.Layouts

/* How a screen sits and shows things. The layout waits for Apply; the rest
   takes effect at once */
ColumnLayout {
    id: form
    property var desk
    property real field: 156                /* how wide a dropdown is */
    property var faces: []                  /* layouts to pick from here: { text, value } */
    readonly property var c: desk.cooler || ({})
    /* A face of the app's own: your layouts bring their own background */
    readonly property bool readyMade: desk.hasScreen && desk.tab === "face" && desk.face !== "custom"
    Layout.fillWidth: true
    spacing: px(5)

    Row_ {
        visible: form.desk.devices.length > 1
        label: "Display"; wide: true
        Dropdown {
            implicitHeight: px(41)
            Layout.fillWidth: true
            Accessible.name: "Which one"
            readonly property int at: Math.max(0, form.desk.devices.findIndex(function(c) { return c.key === form.desk.key }))
            model: form.desk.devices.map(function(c, i) { return { text: (form.desk.screenOnly ? "Panel " : "Cooler ") + (i + 1), value: c.key } })
            currentIndex: at
            onActivated: (i) => { form.desk.selKey = model[i].value; currentIndex = Qt.binding(function() { return at }) }
        }
    }
    Row_ {
        visible: form.desk.hasScreen && form.faces.length > 0
        label: "Layout"; wide: true
        Dropdown {
            implicitHeight: px(41)
            Layout.fillWidth: true
            Accessible.name: "Layout"
            readonly property int at: form.desk.tab === "builtin" ? form.faces.length - 1 : form.desk.tab === "face" ? form.faces.findIndex(function(f) { return f.value === form.desk.face }) : -1
            displayText: at < 0 ? "Picture / GIF" : form.faces[at].text
            model: form.faces
            currentIndex: at
            onActivated: (i) => { form.desk.look(form.faces[i].value === "" ? "builtin" : "face", form.faces[i].value); currentIndex = Qt.binding(function() { return at }) }
        }
    }
    Row_ {
        visible: form.readyMade
        label: "Background"; wide: true
        Dropdown {
            implicitHeight: px(41)
            Layout.fillWidth: true
            Accessible.name: "Background"
            readonly property int at: Math.max(0, screens.backgrounds.findIndex(function(b) { return b.value === form.c.back }))
            model: screens.backgrounds
            currentIndex: at
            onActivated: (i) => { screens.setScreen(form.desk.key, { back: screens.backgrounds[i].value }); currentIndex = Qt.binding(function() { return at }) }
        }
    }
    RowLayout {
        Layout.fillWidth: true; Layout.preferredHeight: px(41)
        spacing: px(13)
        Text { text: "Brightness"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
        AccentSlider {
            id: light
            Layout.fillWidth: true
            from: 20
            Accessible.name: "Screen brightness"
            onMoved2: lightSend.restart()
            /* Follows the screen, except while it is being dragged */
            Binding on value { when: !light.pressed && !lightSend.running; value: form.c.brightness || 100 }
        }
        Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: Math.round(light.value) + " %"; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
        Timer { id: lightSend; interval: 200; onTriggered: screens.setScreen(form.desk.key, { brightness: Math.round(light.value) }) }
    }
    Row_ {
        label: "Rotation"; wide: true
        Dropdown {
            implicitHeight: px(41)
            Layout.fillWidth: true
            Accessible.name: "Rotation"
            model: [0, 90, 180, 270].map(function(t) { return { text: t + "°", value: t } })
            currentIndex: (form.c.turn || 0) / 90
            onActivated: (i) => { screens.setScreen(form.desk.key, { turn: i * 90 }); currentIndex = Qt.binding(function() { return (form.c.turn || 0) / 90 }) }
        }
    }
    Row_ {
        visible: form.readyMade
        label: "Show logo"
        Toggle { name: "Show the TrapShack logo"; checked: form.desk.face === "logo"; onToggled: (on) => form.desk.look("face", on ? "logo" : "cpu") }
    }
    Row_ {
        label: "Temperature"
        Segmented { small: true; options: [ { text: "°C", value: false }, { text: "°F", value: true } ]; current: form.c.fahrenheit === true; onPicked: (v) => screens.setScreen(form.desk.key, { fahrenheit: v }) }
    }
    Row_ {
        label: "Clock"
        Segmented { small: true; options: [ { text: "24 h", value: false }, { text: "12 h", value: true } ]; current: form.c.clock12 === true; onPicked: (v) => screens.setScreen(form.desk.key, { clock12: v }) }
    }
    Row_ {
        label: "Off with the PC"
        hint: "Turns the screen off when you shut down or the PC sleeps. It comes back on with the PC."
        Toggle { name: "Turn the screen off with the PC"; checked: form.c.off_with_pc === true; enabled: form.desk.controlled; opacity: enabled ? 1 : 0.4; onToggled: (on) => screens.setScreen(form.desk.key, { off_with_pc: on }) }
    }
    Row_ {
        label: "TrapShack control"
        hint: (form.desk.verified ? "Confirmed on real hardware. " : "Experimental: not confirmed on real hardware yet. ") + "Off leaves it to its own app."
        Toggle { name: "TrapShack control"; checked: form.desk.controlled; enabled: form.desk.switchable; opacity: enabled ? 1 : 0.4; onToggled: (on) => form.desk.control(on) }
    }
    /* Two programs setting one cooler */
    Row_ {
        visible: !form.desk.screenOnly
        label: "Pause Armoury Crate"
        hint: "While TrapShack runs this cooler. Otherwise Armoury Crate can take the screen and pump back. Nothing is disabled: switch this off and its services start again. You may have to open its window yourself."
        Toggle { name: "Pause Armoury Crate while TrapShack runs this cooler"; checked: form.c.pause_armoury === true; enabled: form.desk.controlled; opacity: enabled ? 1 : 0.4; onToggled: (on) => screens.pauseArmoury(form.desk.key, on) }
    }

    component Row_: RowLayout {
        id: line
        property string label
        property string hint
        property bool wide: false           /* its control fills a column */
        default property alias control: slot.data
        Layout.fillWidth: true
        spacing: px(15)
        Text {
            Layout.fillWidth: true; Layout.preferredWidth: px(13)
            text: line.label; color: theme.text; font.family: theme.body; font.pixelSize: px(18); elide: Text.ElideRight
            HoverHandler { id: over }
            Tip { visible: line.hint !== "" && over.hovered; text: line.hint; width: px(358) }
        }
        RowLayout { id: slot; Layout.fillWidth: line.wide; Layout.preferredWidth: line.wide ? form.field : implicitWidth; Layout.maximumWidth: line.wide ? form.field : implicitWidth; Layout.alignment: Qt.AlignRight }
    }
}
