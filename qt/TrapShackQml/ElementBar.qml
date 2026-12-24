import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The words on a screen and how they look, or whatever part is chosen.
   While a picture is on its way: how it lies on the screen */
Card {
    id: bar
    property var desk
    property var ed
    signal more()
    readonly property bool placing: desk.pick !== null
    readonly property var one: ed.one || ({ kind: "text", style: "number", size: 24 })
    readonly property bool words: ["text", "time", "date"].indexOf(one.kind) >= 0
    readonly property bool named: ["time", "date", "logo", "wordmark"].indexOf(one.kind) < 0 && one.style !== "plain"
    readonly property bool logo: one.kind === "logo" || one.kind === "wordmark"

    PanelHead {
        id: head
        text: bar.placing ? "Your Image" : bar.ed.one && bar.one.kind !== "text" ? bar.ed.nameOf(bar.one) : "Custom Text"
        icon: bar.placing ? icons.picture : bar.ed.group ? bar.ed.group.icon : icons.letters
    }
    PlaceForm { visible: bar.placing; desk: bar.desk; x: px(24); width: parent.width - px(44); y: head.height + px(5) }

    ColumnLayout {
        visible: !bar.placing
        x: px(24); width: parent.width - px(44); y: head.height + px(6) + (parent.height - head.height - px(14) - height) / 2; height: Math.min(parent.height - head.height - px(14), px(110))
        spacing: px(8)
        RowLayout {
            Layout.fillWidth: true
            spacing: px(11)
            Field {
                id: field
                objectName: "elementText"
                Layout.fillWidth: true; implicitHeight: px(40)
                enabled: bar.named; opacity: enabled ? 1 : 0.4
                maximumLength: 20                   /* the service takes 80 bytes, whatever the alphabet */
                placeholderText: bar.ed.one ? bar.named ? "Automatic label" : bar.ed.nameOf(bar.one) : "Type to add text"
                Accessible.name: "Text"
                property bool begun: false          /* one step back for all that is typed in one go */
                onActiveFocusChanged: begun = false
                Binding on text { when: !field.activeFocus || !bar.ed.one; value: bar.ed.one && bar.named ? bar.one.text || "" : "" }
                onTextEdited: {
                    if(!bar.ed.one) { if(text !== "") bar.ed.add("text", "number", text); begun = true; return }
                    if(!begun) { bar.ed.begin(); begun = true }
                    bar.ed.write(text)
                }
            }
            Pick {
                Layout.preferredWidth: px(162); name: "Font"; enabled: bar.ed.one !== null && !bar.logo
                options: root.widgetFonts
                value: bar.one.font || "modern"
                onChose: (v) => bar.ed.change({ font: v })
            }
            Pick {
                Layout.preferredWidth: px(82); name: "Size"; enabled: bar.ed.one !== null; menuWidth: px(100)
                options: [5, 8, 10, 12, 15, 18, 20, 24, 28, 32, 36, 40, 46, 52, 58, 64, 72, 80, 90, 100].map(function(n) { return { text: String(n), value: n } })
                value: bar.one.size
                other: bar.ed.one ? String(bar.one.size) : ""
                onChose: (v) => bar.ed.change({ size: v })
            }
            ColorButton {
                enabled: bar.ed.one !== null
                usual: bar.one.colour !== undefined
                value: bar.one.colour || bar.ed.usual(bar.one); usualTip: bar.ed.usualTip(bar.one)
                onPicked: (c) => bar.ed.style("colour", String(c))
                onCleared: bar.ed.style("colour", "")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: px(7)
            Repeater {
                model: bar.words ? [ { key: "bold", text: "B", tip: "Bold" }, { key: "italic", text: "I", tip: "Italic" }, { key: "underline", text: "U", tip: "Underlined" } ] : []
                Choice {
                    Layout.preferredWidth: px(62); implicitHeight: px(38)
                    enabled: bar.ed.one !== null
                    name: modelData.tip; tip: modelData.tip
                    on: bar.one[modelData.key] === true
                    onClicked: bar.ed.style(modelData.key, !on)
                    Text { anchors.centerIn: parent; text: modelData.text; color: theme.text; font.family: index === 1 ? "Georgia" : theme.body; font.pixelSize: px(20); font.bold: index === 0; font.italic: index === 1; font.underline: index === 2 }
                }
            }
            Pick {
                visible: !bar.words && bar.ed.group !== null && bar.ed.group.kinds.length > 1
                Layout.fillWidth: true; Layout.preferredWidth: px(170); name: "Shows"
                options: bar.ed.group ? bar.ed.group.kinds.map(function(k) { return { text: bar.ed.sensorName(k), value: k } }) : []
                value: bar.one.kind
                onChose: (v) => bar.ed.turnInto(v)
            }
            Pick {
                visible: bar.ed.kindOf(bar.one.kind).ring === true
                Layout.fillWidth: true; Layout.preferredWidth: px(120); name: "Style"
                options: root.widgetStyles; value: bar.one.style || "number"
                onChose: (v) => bar.ed.change({ style: v })
            }
            Item { Layout.fillWidth: bar.words || bar.logo }
            Repeater {
                model: [ { icon: icons.textLeft, tip: "To the left" }, { icon: icons.textMiddle, tip: "To the middle" }, { icon: icons.textRight, tip: "To the right" } ]
                Choice {
                    Layout.preferredWidth: px(bar.words ? 64 : 48); implicitHeight: px(38)
                    enabled: bar.ed.one !== null
                    icon: modelData.icon; name: modelData.tip; tip: modelData.tip
                    on: bar.ed.one !== null && Math.abs(screens.place(bar.ed.key, bar.one, index, 1).x - bar.one.x) <= 2
                    onClicked: bar.ed.align(index, -1)
                }
            }
            Item { Layout.fillWidth: bar.words || bar.logo }
            Btn { implicitWidth: px(56); implicitHeight: px(38); icon: icons.sliders; tip: "Everything about this part"; enabled: bar.ed.one !== null; onClicked: bar.more() }
        }
    }

    component Pick: PickOne { implicitHeight: px(40) }
}
