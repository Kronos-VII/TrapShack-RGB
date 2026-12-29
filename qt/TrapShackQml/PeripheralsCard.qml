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
    readonly property string sought: search.text.trim().toLowerCase()
    readonly property int most: 40          /* rows at a time */
    readonly property var matches: sought === "" ? [] : all.filter(function(p) {
        var words = (p.brand + " " + p.name + " " + p.type).toLowerCase()
        return card.sought.split(/\s+/).every(function(w) { return words.indexOf(w) >= 0 })
    })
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

        RowLayout {
            Layout.fillWidth: true
            spacing: px(18)
            Heading { Layout.fillWidth: true; text: "Keyboards & Mice" }
            Field {
                id: search
                objectName: "peripheralSearch"
                Layout.preferredWidth: px(330); implicitHeight: px(42)
                leftPadding: px(44); font.pixelSize: theme.fontText
                placeholderText: "Search by name or brand"
                Accessible.name: "Search keyboards and mice"
                Keys.onEscapePressed: clear()
                Icon { x: px(13); anchors.verticalCenter: parent.verticalCenter; path: icons.search; size: px(22); color: theme.soft }
            }
        }
        Text {
            Layout.fillWidth: true; Layout.topMargin: px(8)
            wrapMode: Text.WordWrap; lineHeight: 1.2
            text: "Off until you switch one on: TrapShack doesn't open it or send it anything. Mousepads, headsets, keypads, game controllers and laptop keyboards too."
            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
        }

        Repeater {
            model: card.sought === "" ? card.here : card.matches.slice(0, card.most)
            PeripheralRow { entry: modelData; divider: index < (card.sought === "" ? card.here.length : Math.min(card.most, card.matches.length)) - 1 }
        }
        Text {
            visible: text !== ""
            Layout.topMargin: px(18)
            text: card.sought === "" ? card.here.length === 0 ? "None that TrapShack supports is plugged in." : ""
                : card.matches.length === 0 ? "Nothing matches \u201c" + search.text.trim() + "\u201d."
                : card.matches.length > card.most ? card.matches.length - card.most + " more. Type a little more of the name." : ""
            color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText
        }

        Btn {
            visible: card.sought === ""
            Layout.topMargin: px(18)
            implicitHeight: px(44)
            text: card.expanded ? "Show Less" : "Show Other Brands"
            onClicked: card.expanded = !card.expanded
        }

        Flow {
            visible: card.expanded && card.sought === ""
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
            model: card.sought === "" ? card.others : []
            PeripheralRow { entry: modelData; divider: index < card.others.length - 1 }
        }
    }
}
