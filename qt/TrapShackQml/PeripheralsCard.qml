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

    implicitHeight: col.implicitHeight + px(51)

    component PeripheralRow: SettingRow {
        property var entry
        title: entry.name
        text: entry.type + (entry.on ? " · TrapShack controls its lights" : entry.found ? " · Plugged in, left alone" : "")
        Toggle { name: entry.name; checked: entry.on; onToggled: (on) => app.setPeripheral(entry.name, on) }
    }

    ColumnLayout {
        id: col
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.leftMargin: px(33); anchors.rightMargin: px(33); anchors.topMargin: px(28)
        spacing: 0

        Heading { text: "Keyboards & Mice" }
        Text {
            Layout.fillWidth: true; Layout.topMargin: px(8)
            wrapMode: Text.WordWrap; lineHeight: 1.2
            text: "Off until you switch one on: TrapShack doesn't open it or send it anything. Mousepads, headsets, keypads, game controllers and laptop keyboards too."
            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
        }

        Repeater {
            model: card.here
            PeripheralRow { entry: modelData; divider: index < card.here.length - 1 }
        }
        Text {
            visible: card.here.length === 0
            Layout.topMargin: px(18)
            text: "None that TrapShack supports is plugged in."
            color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText
        }

        Btn {
            Layout.topMargin: px(18)
            implicitHeight: px(44)
            text: card.expanded ? "Show Less" : "Show Other Brands"
            onClicked: card.expanded = !card.expanded
        }

        Flow {
            visible: card.expanded
            Layout.fillWidth: true; Layout.topMargin: px(18)
            spacing: px(10)
            Repeater {
                model: card.expanded ? card.brands : []
                Btn {
                    implicitHeight: px(41)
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
