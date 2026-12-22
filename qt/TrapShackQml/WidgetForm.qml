import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The chosen widget: what it shows, how it looks and where it sits */
ColumnLayout {
    id: form
    property var ed                         /* the LayoutEditor */
    readonly property var one: ed && ed.one ? ed.one : ({ kind: "text", style: "number", size: px(6), x: 0, y: 0 })
    readonly property var group: ed ? ed.group : null
    readonly property color usual: one.kind === "logo" ? theme.accent : theme.text
    spacing: px(10)

    Labelled {
        label: "Widget"
        Dropdown {
            id: groups
            Layout.fillWidth: true
            Accessible.name: "Widget"
            readonly property int at: form.ed ? form.ed.groups.indexOf(form.group) : -1
            model: form.ed ? form.ed.groups.map(function(g) { return { text: g.name, value: g.kinds[0] } }) : []
            currentIndex: at
            onActivated: (i) => { if(i !== at) form.ed.turnInto(form.ed.groups[i].kinds[0]); currentIndex = Qt.binding(function() { return groups.at }) }
        }
    }
    Labelled {
        visible: form.group !== null && form.group.kinds.length > 1
        label: form.one.kind === "time" || form.one.kind === "date" ? "Shows" : "Sensor"
        Dropdown {
            id: sensor
            Layout.fillWidth: true
            Accessible.name: "Sensor"
            readonly property var kinds: form.group ? form.group.kinds : []
            readonly property int at: kinds.indexOf(form.one.kind)
            model: kinds.map(function(k) { return { text: form.ed.sensorName(k), value: k } })
            currentIndex: at
            onActivated: (i) => { form.ed.turnInto(kinds[i]); currentIndex = Qt.binding(function() { return sensor.at }) }
        }
    }
    Labelled {
        visible: form.ed ? form.ed.kindOf(form.one.kind).ring === true : false
        label: "Style"
        Dropdown {
            id: style
            Layout.fillWidth: true
            Accessible.name: "Style"
            readonly property var styles: [ { text: "Number", value: "number" }, { text: "No label", value: "plain" }, { text: "Ring", value: "ring" }, { text: "Bar", value: "bar" } ]
            readonly property int at: styles.findIndex(function(s) { return s.value === form.one.style })
            model: styles
            currentIndex: at
            onActivated: (i) => { form.ed.change({ style: styles[i].value }); currentIndex = Qt.binding(function() { return style.at }) }
        }
    }
    Labelled {
        label: "Color"
        Item {
            implicitWidth: px(49); implicitHeight: px(49)
            Surface { look: SurfaceArt.Button }
            Rectangle { anchors.fill: parent; anchors.margins: px(6); radius: px(4); color: form.one.colour || form.usual }
        }
        HexField { Layout.fillWidth: true; value: form.one.colour || form.usual; onPicked: (c) => form.ed.paint(String(c)) }
        Btn { text: "Auto"; variant: "ghost"; implicitWidth: px(67); tip: "The layout's own color"; enabled: form.one.colour !== undefined; onClicked: form.ed.paint("") }
    }
    Flow {
        Layout.fillWidth: true
        spacing: px(6)
        Repeater {
            model: app.quickColors.length
            Rectangle {
                readonly property string shade: String(app.quickColors[index].color)
                readonly property bool on: (form.one.colour || "").toUpperCase() === shade.toUpperCase()
                width: px(23); height: px(23); radius: px(12)
                color: shade
                border.color: on ? "#FFFFFF" : theme.line; border.width: on ? 2 : 1
                Clickable { name: "Color " + parent.shade; round: px(12); anchors.fill: parent; onClicked: form.ed.paint(parent.shade) }
            }
        }
    }
    Labelled {
        visible: form.one.kind !== "date" && form.one.kind !== "logo"
        label: "Font"
        Dropdown {
            id: face
            Layout.fillWidth: true
            Accessible.name: "Font"
            readonly property var faces: [ { text: "Modern", value: "modern" }, { text: "Clean", value: "clean" } ]
            readonly property int at: form.one.font === "clean" ? 1 : 0
            model: faces
            currentIndex: at
            onActivated: (i) => { form.ed.change({ font: faces[i].value }); currentIndex = Qt.binding(function() { return face.at }) }
        }
    }
    Labelled {
        visible: ["time", "date", "logo"].indexOf(form.one.kind) < 0 && form.one.style !== "plain"
        label: form.one.kind === "text" ? "Text" : "Label"
        Field {
            id: words
            Layout.fillWidth: true
            maximumLength: 20                   /* the service takes 80 bytes, whatever the alphabet */
            placeholderText: "The usual"
            Accessible.name: "Text"
            Binding on text { when: !words.activeFocus; value: form.one.text || "" }
            onActiveFocusChanged: if(activeFocus) form.ed.remember()
            onTextEdited: form.ed.write(text)
        }
    }
    RowLayout {
        Layout.fillWidth: true; Layout.topMargin: 2
        spacing: px(13)
        Text { text: "Size"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
        AccentSlider {
            id: size
            Layout.fillWidth: true
            from: 5
            Accessible.name: "Size"
            onPressedChanged: if(pressed) form.ed.remember()
            onMoved2: (v) => form.ed.set({ size: v })
            Binding on value { when: !size.pressed; value: form.one.size }
        }
        Text { Layout.preferredWidth: px(31); horizontalAlignment: Text.AlignRight; text: Math.round(form.one.size); color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.features: { "tnum": 1 } }
    }
    Labelled {
        label: "Position"
        Text { text: "X"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
        Place { axis: "x"; length: form.ed ? form.ed.desk.panelWidth : 1 }
        Text { text: "Y"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
        Place { axis: "y"; length: form.ed ? form.ed.desk.panelHeight : 1 }
        Spots { }
    }

    component Labelled: ColumnLayout {
        id: labelled
        property string label
        default property alias control: slot.data
        Layout.fillWidth: true
        spacing: px(4)
        Text { text: labelled.label; color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
        RowLayout { id: slot; Layout.fillWidth: true; spacing: px(10) }
    }
    /* The nine usual spots */
    component Spots: Grid {
        columns: 3; spacing: 2
        Repeater {
            model: ["Top left", "Top middle", "Top right", "Middle left", "Center", "Middle right", "Bottom left", "Bottom middle", "Bottom right"]
            Rectangle {
                width: px(17); height: px(15); radius: 2
                color: spot.containsMouse ? theme.accent : theme.lineHi
                Clickable { id: spot; name: modelData; round: 2; anchors.fill: parent; onClicked: form.ed.change(screens.place(form.ed.key, form.one, index % 3, Math.floor(index / 3))) }
                Tip { visible: spot.containsMouse; text: modelData; delay: 300 }
            }
        }
    }
    /* Where it is, in the screen's own dots */
    component Place: Field {
        id: place
        property string axis
        property int length
        Layout.fillWidth: true; Layout.preferredWidth: px(51)
        horizontalAlignment: Text.AlignHCenter
        Accessible.name: "Position " + axis.toUpperCase()
        validator: IntValidator { bottom: 0; top: 9999 }
        Binding on text { when: !place.activeFocus; value: form.ed.one ? String(Math.round(form.ed.one[place.axis] / 1000 * place.length)) : "" }
        onEditingFinished: {
            var at = Math.max(0, Math.min(1000, Math.round(Number(text) / length * 1000))), to = {}
            if(!form.ed.one || at === form.ed.one[axis]) return
            to[axis] = at
            form.ed.change(to)
        }
    }
}
