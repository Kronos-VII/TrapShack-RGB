import QtQuick
import QtQuick.Layouts

/* Everything connected, as it looks now. Open one for its own colours and zones */
ScrollPage {
    id: page
    objectName: "devicesPage"
    /* Fans, the screens the service runs, then the other lit devices */
    readonly property var parts: {
        var out = [], fans = 0, i
        for(i = 0; i < root.aios.length; i++) out.push({ picture: "cooler", name: "AIO Display" + (root.aios.length > 1 ? " " + (i + 1) : ""), detail: "LCD screen + pump", made: root.aios[i].name, cooler: root.aios[i].key, open: "aio" })
        for(i = 0; i < root.bars.length; i++) out.push({ picture: "panel", name: "Temperature Display", detail: root.screenSize(root.bars[i]) + " LCD panel", made: root.bars[i].name, cooler: root.bars[i].key, open: "screens" })
        for(i = 0; i < app.devices.length; i++) {
            var d = app.devices[i]
            var card = { picture: root.pictureOf(d), name: root.pictureOf(d) === "fans" ? d.title.replace(d.type, "RGB Fans") : d.title, detail: d.leds + (d.leds === 1 ? " LED" : " LEDs"), made: d.name, device: d.index }
            if(card.picture === "fans") out.splice(fans++, 0, card); else out.push(card)
        }
        return out
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: px(15)
        Text {
            Layout.fillWidth: true
            /* How many, and how many of them need a look */
            readonly property int silent: screens.coolers.filter(function(c) { return c.state !== "ready" && c.state !== "standby" }).length
            text: root.scanShown ? "Looking for hardware…"
                : page.parts.length === 0 ? "" : page.parts.length + (page.parts.length === 1 ? " device found" : " devices found") + (silent > 0 ? "  \u00b7  " + silent + " not answering" : "")
            color: theme.text2; font.family: theme.body; font.pixelSize: px(17); elide: Text.ElideRight
        }
        Btn { text: "Device updates"; variant: "ghost"; onClicked: root.openSettings("firmware") }
        Btn { text: app.userScan ? "Looking…" : "Refresh"; icon: icons.refresh; enabled: !app.userScan; onClicked: app.rescan() }
    }

    /* Nothing yet and still looking: placeholder cards */
    GridLayout {
        visible: root.scanShown && page.parts.length === 0
        Layout.fillWidth: true
        columns: cards.fit
        columnSpacing: theme.gap; rowSpacing: theme.gap
        Repeater {
            model: 6
            Shimmer { Layout.fillWidth: true; implicitHeight: px(317); radius: theme.rHero; opacity: 1 - index * 0.12 }
        }
    }

    Card {
        visible: page.parts.length > 0
        Layout.fillWidth: true
        implicitHeight: Math.max(cards.implicitHeight + px(31), page.room - y - (extra.visible ? extra.implicitHeight + page.spacing : 0))
        GridLayout {
            id: cards
            readonly property int fit: Math.max(1, Math.floor((page.width - 60) / 290))
            readonly property int lines: Math.ceil(page.parts.length / columns)
            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(15); y: px(15)
            columns: Math.min(fit, Math.max(3, page.parts.length >= fit ? fit : page.parts.length))
            columnSpacing: theme.gap; rowSpacing: theme.gap
            Repeater {
                model: page.parts.length
                HardwareCard { Layout.fillWidth: true; Layout.preferredWidth: px(358); implicitHeight: px(317); tall: true; part: page.parts[index] || null }
            }
            /* The last row keeps its shape */
            Repeater {
                model: cards.lines * cards.columns - page.parts.length
                Item { Layout.fillWidth: true; Layout.preferredWidth: px(358); implicitHeight: 1 }
            }
        }
    }

    EmptyState {
        visible: page.parts.length === 0 && !app.scanning
        icon: icons.devices
        title: "No devices found yet"
        text: "Close other RGB apps like Armoury Crate or iCUE so TrapShack can reach your hardware, then refresh."
        action: "Refresh"
        onActed: app.rescan()
    }

    PeripheralsCard { id: extra; objectName: "peripherals"; Layout.fillWidth: true }
}
