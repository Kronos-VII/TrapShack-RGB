import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The chosen part of a layout: what it shows, how it looks and where it is */
ColumnLayout {
    id: form
    property var desk
    property var ed                         /* the LayoutDraft */
    property string open: "place"                /* "place" or "words": the part folded out */
    readonly property var one: ed.one || ({ kind: "text", style: "number", size: 5, x: 0, y: 0 })
    readonly property var group: ed.group
    readonly property bool logo: one.kind === "logo" || one.kind === "wordmark"
    readonly property bool metric: ed.kindOf(one.kind).ring === true
    readonly property bool words: ["text", "time", "date"].indexOf(one.kind) >= 0
    spacing: px(6)

    /* Its kind, lit like the tile it came from */
    PickOne {
        Layout.fillWidth: true; Layout.bottomMargin: px(4); implicitHeight: px(42)
        look: SurfaceArt.RowOn; font.pixelSize: theme.fontText
        name: "Kind"; icon: form.group ? form.group.icon : ""
        options: form.ed.groups.map(function(g) { return { text: g.name + (g.name.indexOf(" and ") < 0 ? " Widget" : ""), value: g.kinds[0] } })
        value: form.group ? form.group.kinds[0] : ""
        onChose: (v) => form.ed.turnInto(v)
    }
    Line_ {
        visible: form.group !== null && form.group.kinds.length > 1
        label: form.words || form.logo ? "Shows" : "Sensor"
        PickOne {
            Layout.fillWidth: true; implicitHeight: px(32); name: "Sensor"
            options: form.group ? form.group.kinds.map(function(k) { return { text: form.ed.sensorName(k), value: k } }) : []
            value: form.one.kind
            onChose: (v) => form.ed.turnInto(v)
        }
    }
    Line_ {
        visible: ["time", "date"].indexOf(form.one.kind) < 0 && !form.logo && form.one.style !== "plain"
        label: form.one.kind === "text" ? "Text" : "Label"
        Field {
            id: words
            Layout.fillWidth: true; implicitHeight: px(32); font.pixelSize: theme.fontSmall
            maximumLength: 20                   /* the service takes 80 bytes, whatever the alphabet */
            placeholderText: "Automatic"
            Accessible.name: "Label"
            Binding on text { when: !words.activeFocus; value: form.one.text || "" }
            property bool begun: false          /* one step back for all that is typed in one go */
            onActiveFocusChanged: begun = false
            onTextEdited: { if(!begun) form.ed.begin(); begun = true; form.ed.write(text) }
        }
    }
    Line_ {
        visible: ["cpu_temp", "gpu_temp", "coolant", "cpu", "gpu"].indexOf(form.one.kind) >= 0
        label: "Unit"
        PickOne {
            Layout.fillWidth: true; implicitHeight: px(32); name: "Unit, for the whole screen"
            options: [ { text: "Celsius (°C)", value: false }, { text: "Fahrenheit (°F)", value: true } ]
            value: form.desk.cooler !== null && form.desk.cooler.fahrenheit === true
            onChose: (v) => screens.setScreen(form.desk.key, { fahrenheit: v })
        }
    }
    Line_ {
        label: "Size"
        Item { Layout.fillWidth: true }
        Number_ {
            Layout.preferredWidth: px(76)
            readonly property real short_: Math.min(form.desk.panelWidth, form.desk.panelHeight)
            name: "Height in dots"; unit: " px"
            value: Math.round(form.one.size / 100 * short_)
            onTyped: (v) => form.ed.change({ size: Math.max(5, Math.min(100, Math.round(v / short_ * 100))) })
        }
    }
    Line_ {
        label: "Color"
        Item { Layout.fillWidth: true }
        ColorButton { implicitWidth: px(32); implicitHeight: px(32); usual: form.one.colour !== undefined; value: hex.value; usualTip: form.ed.usualTip(form.one); onPicked: (c) => form.ed.style("colour", String(c)); onCleared: form.ed.style("colour", "") }
        HexField { id: hex; Layout.preferredWidth: px(94); implicitHeight: px(32); leftPadding: px(9); rightPadding: px(4); font.pixelSize: theme.fontSmall; value: form.one.colour || form.ed.usual(form.one); onPicked: (c) => form.ed.style("colour", String(c)) }
    }
    Line_ {
        visible: form.metric && form.one.style !== "plain" && form.one.style !== "number"
        label: "Accent"
        Item { Layout.fillWidth: true }
        ColorButton { name: "Accent Color"; implicitWidth: px(32); implicitHeight: px(32); usual: form.one.light !== undefined; value: glow.value; onPicked: (c) => form.ed.style("light", String(c)); onCleared: form.ed.style("light", "") }
        HexField { id: glow; Layout.preferredWidth: px(94); implicitHeight: px(32); leftPadding: px(9); rightPadding: px(4); font.pixelSize: theme.fontSmall; value: form.one.light || form.ed.usualLight(form.one); onPicked: (c) => form.ed.style("light", String(c)) }
    }
    Line_ {
        label: "Background"
        PickOne {
            Layout.fillWidth: true; implicitHeight: px(32); name: "Background of the screen"
            options: screens.backgrounds; value: form.ed.behind ? undefined : form.ed.back; other: "Your Image"
            onChose: (v) => form.ed.setBack(v)
        }
    }
    Line_ {
        visible: form.metric
        label: "Style"
        PickOne { Layout.fillWidth: true; implicitHeight: px(32); name: "Style"; options: root.widgetStyles; value: form.one.style || "number"; onChose: (v) => form.ed.change({ style: v }) }
    }

    Fold { title: "Position & Size"; icon: icons.fit; key: "place" }
    ColumnLayout {
        visible: form.open === "place"
        Layout.fillWidth: true; Layout.leftMargin: px(8); Layout.rightMargin: px(4)
        spacing: px(6)
        RowLayout {
            Layout.fillWidth: true
            spacing: px(8)
            Words { text: "X" }
            Number_ { Layout.fillWidth: true; name: "Position from the left"; value: Math.round(form.one.x / 1000 * form.desk.panelWidth); onTyped: (v) => form.ed.change({ x: Math.max(0, Math.min(1000, Math.round(v / form.desk.panelWidth * 1000))) }) }
            Words { text: "Y" }
            Number_ { Layout.fillWidth: true; name: "Position from the top"; value: Math.round(form.one.y / 1000 * form.desk.panelHeight); onTyped: (v) => form.ed.change({ y: Math.max(0, Math.min(1000, Math.round(v / form.desk.panelHeight * 1000))) }) }
            Grid {
                columns: 3; spacing: 2
                Repeater {
                    model: ["Top left", "Top middle", "Top right", "Middle left", "Center", "Middle right", "Bottom left", "Bottom middle", "Bottom right"]
                    Rectangle {
                        width: px(16); height: px(11); radius: 2
                        color: spot.containsMouse ? theme.accent : "#4A4A4E"
                        Clickable { id: spot; name: modelData; round: 2; anchors.fill: parent; onClicked: form.ed.align(index % 3, Math.floor(index / 3)) }
                        Tip { visible: spot.containsMouse; text: modelData; delay: 300 }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: px(8)
            Words { text: "Size" }
            AccentSlider {
                id: size
                Layout.fillWidth: true
                from: 5
                Accessible.name: "Size"
                property bool begun: false          /* one step back for one drag */
                onPressedChanged: begun = false
                onMoved2: (v) => { if(!begun) form.ed.begin(); begun = pressed; form.ed.set({ size: v }) }
                Binding on value { when: !size.pressed; value: form.one.size }
            }
        }
    }
    Fold { visible: !form.logo; title: "Text Style"; icon: icons.letters; key: "words" }
    ColumnLayout {
        visible: form.open === "words" && !form.logo
        Layout.fillWidth: true; Layout.leftMargin: px(8); Layout.rightMargin: px(4)
        spacing: px(6)
        Line_ {
            label: "Font"
            PickOne { Layout.fillWidth: true; implicitHeight: px(32); name: "Font"; options: root.widgetFonts; value: form.one.font || "modern"; onChose: (v) => form.ed.change({ font: v }) }
        }
        RowLayout {
            visible: form.words
            spacing: px(6)
            Repeater {
                model: [ { key: "bold", text: "Bold" }, { key: "italic", text: "Italic" }, { key: "underline", text: "Underline" } ]
                Choice { Layout.fillWidth: true; implicitHeight: px(32); implicitWidth: px(60); text: modelData.text; on: form.one[modelData.key] === true; onClicked: form.ed.style(modelData.key, !on) }
            }
        }
    }

    component Words: Text { color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall }
    component Line_: RowLayout {
        id: line
        property string label
        default property alias control: slot.data
        Layout.fillWidth: true; Layout.leftMargin: px(8); Layout.rightMargin: px(4)
        spacing: px(8)
        Words { Layout.preferredWidth: px(82); text: line.label }
        RowLayout { id: slot; Layout.fillWidth: true; spacing: px(8) }
    }
    /* A whole number to type, with what it counts behind it */
    component Number_: Field {
        id: number
        property int value
        property string name
        property string unit: ""
        signal typed(int value)
        Layout.preferredWidth: px(56); implicitHeight: px(32); leftPadding: px(6); rightPadding: px(6)
        font.pixelSize: theme.fontSmall
        horizontalAlignment: Text.AlignHCenter
        Accessible.name: name
        validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}( px)?/ }
        Binding on text { when: !number.activeFocus; value: number.value + number.unit }
        onEditingFinished: { var v = parseInt(text); if(!isNaN(v) && v !== value) typed(v) }
    }
    component Fold: Card {
        id: fold
        property string title
        property string icon
        property string key
        Layout.fillWidth: true; implicitHeight: px(42); Layout.topMargin: px(1)
        look: SurfaceArt.Tile; hovered: fm.containsMouse
        Icon { x: px(12); anchors.verticalCenter: parent.verticalCenter; path: fold.icon; size: px(25); stroke: 1.6; color: theme.text }
        Words { x: px(46); anchors.verticalCenter: parent.verticalCenter; text: fold.title; font.pixelSize: theme.fontText }
        Icon { anchors.right: parent.right; anchors.rightMargin: px(8); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(20); stroke: 2; color: theme.text; rotation: form.open === fold.key ? 90 : 0 }
        Clickable { id: fm; name: fold.title; round: theme.rTile; anchors.fill: parent; onClicked: form.open = form.open === fold.key ? "" : fold.key }
    }
}
