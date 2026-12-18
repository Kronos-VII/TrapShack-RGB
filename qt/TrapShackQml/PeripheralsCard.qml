import QtQuick
import QtQuick.Layouts

/* Keyboards, mice and the like: off until switched on here. The ones
   plugged in come first; every other supported one is a brand away */
Card {
    id: card
    readonly property var all: app.peripherals
    readonly property var here: all.filter(function(p) { return p.on || p.found })
    property string brand: ""           /* the brand being looked at */
    property bool   expanded: false     /* the other brands are shown */
    readonly property var brands: {
        var seen = {}, out = []
        for(var i = 0; i < all.length; i++)
            if(!seen[all[i].brand]) { seen[all[i].brand] = true; out.push(all[i].brand) }
        return out.sort(function(a, b) { return a.localeCompare(b) })
    }
    readonly property var others: expanded && brand !== "" ? all.filter(function(p) { return p.brand === card.brand && !p.on && !p.found }) : []

    implicitHeight: col.implicitHeight + 40

    component PeripheralRow: SettingRow {
        property var entry
        title: entry.name
        text: entry.type + (entry.on ? " · TrapShack controls its lights" : entry.found ? " · Plugged in, left alone" : "")
        Toggle { name: entry.name; checked: entry.on; onToggled: (on) => app.setPeripheral(entry.name, on) }
    }

    ColumnLayout {
        id: col
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.leftMargin: 26; anchors.rightMargin: 26; anchors.topMargin: 22
        spacing: 0

        Text { text: "Keyboards & mice"; color: theme.text; font.family: theme.body; font.pixelSize: 16; font.weight: Font.DemiBold }
        Text {
            Layout.fillWidth: true; Layout.topMargin: 6
            wrapMode: Text.WordWrap; lineHeight: 1.2
            text: "Off until you switch one on: TrapShack doesn't open it or send it anything. Mousepads, headsets, keypads, game controllers and laptop keyboards too."
            color: theme.text2; font.family: theme.body; font.pixelSize: 13
        }

        Repeater {
            model: card.here
            PeripheralRow { entry: modelData; divider: index < card.here.length - 1 }
        }
        Text {
            visible: card.here.length === 0
            Layout.topMargin: 14
            text: "None that TrapShack supports is plugged in."
            color: theme.muted; font.family: theme.body; font.pixelSize: 13
        }

        Btn {
            Layout.topMargin: 14
            implicitHeight: 34
            text: card.expanded ? "Show less" : "Show other brands"
            onClicked: card.expanded = !card.expanded
        }

        Flow {
            visible: card.expanded
            Layout.fillWidth: true; Layout.topMargin: 14
            spacing: 8
            Repeater {
                model: card.expanded ? card.brands : []
                Btn {
                    implicitHeight: 32
                    text: modelData
                    variant: card.brand === modelData ? "primary" : "secondary"
                    onClicked: card.brand = card.brand === modelData ? "" : modelData
                }
            }
        }

        Repeater {
            model: card.others
            PeripheralRow { entry: modelData; divider: index < card.others.length - 1 }
        }
    }
}
