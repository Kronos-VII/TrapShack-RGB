import QtQuick
import QtQuick.Layouts

/* Everything connected, as it looks now. Open one for its own colours and zones */
ScrollPage {
    id: page
    objectName: "devicesPage"
    /* Fans, the screens the service runs, then the other lit devices */
    readonly property var parts: {
        var out = [], fans = 0, i
        for(i = 0; i < root.aios.length; i++) out.push({ picture: "cooler", name: root.aioName(root.aios[i].key), detail: "LCD screen + pump", made: root.aios[i].name, cooler: root.aios[i].key, open: "aio" })
        for(i = 0; i < root.bars.length; i++) out.push({ picture: "panel", name: "Temperature Display", detail: root.screenSize(root.bars[i]) + " LCD panel", made: root.bars[i].name, cooler: root.bars[i].key, open: "screens" })
        for(i = 0; i < app.devices.length; i++) {
            var d = app.devices[i]
            var card = { picture: root.pictureOf(d), name: root.pictureOf(d) === "fans" ? d.title.replace(d.type, "RGB Fans") : d.title, detail: d.leds + (d.leds === 1 ? " LED" : " LEDs"), made: d.name, device: d.index }
            if(card.picture === "fans") out.splice(fans++, 0, card); else out.push(card)
        }
        return out
    }

    /* How many of them need a look */
    readonly property int silent: screens.coolers.filter(function(c) { return c.state !== "ready" && c.state !== "standby" }).length

    /* Nothing yet and still looking: placeholder cards */
    GridLayout {
        visible: root.scanShown && page.parts.length === 0
        Layout.fillWidth: true
        columns: cards.fit
        columnSpacing: theme.gap; rowSpacing: theme.gap
        Repeater {
            model: 6
            Shimmer { Layout.fillWidth: true; implicitHeight: px(294); radius: theme.rHero; opacity: 1 - index * 0.12 }
        }
    }

    Card {
        visible: page.parts.length > 0
        Layout.fillWidth: true
        implicitHeight: Math.max(cards.y + cards.implicitHeight + px(15), page.room - y - (extra.visible ? extra.implicitHeight + page.spacing : 0))
        PanelHead {
            id: head
            text: "Connected Devices"
            Text { visible: page.width > px(900); text: page.parts.length + (page.parts.length === 1 ? " device" : " devices") + (page.silent > 0 ? ", " + page.silent + " not answering" : ""); color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
            Btn { text: app.firmware.some(function(one) { return one.standing === "older" }) ? "Update Available" : "Device Updates"; icon: icons.arrowDown; implicitHeight: px(38); onClicked: root.openSettings("firmware") }
            Btn { text: app.userScan ? "Looking…" : "Refresh"; icon: icons.refresh; implicitHeight: px(38); enabled: !app.userScan; onClicked: app.rescan() }
        }
        GridLayout {
            id: cards
            readonly property int fit: Math.max(1, Math.floor((page.width - px(30)) / px(290)))
            readonly property int lines: Math.ceil(page.parts.length / columns)
            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(15); y: head.height + px(12)
            columns: Math.min(fit, Math.max(3, page.parts.length >= fit ? fit : page.parts.length))
            columnSpacing: theme.gap; rowSpacing: theme.gap
            Repeater {
                model: page.parts.length
                HardwareCard { Layout.fillWidth: true; Layout.preferredWidth: px(358); implicitHeight: px(294); tall: true; part: page.parts[index] || null }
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
