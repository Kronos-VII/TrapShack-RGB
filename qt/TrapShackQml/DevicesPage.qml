import QtQuick
import QtQuick.Layouts

/* Everything connected, as it looks now. Open one for its own colours and zones */
ScrollPage {
    id: page
    objectName: "devicesPage"
    /* Fans, the screens the service runs, then the other lit devices */
    readonly property var parts: {
        var out = [], fans = 0, i
        for(i = 0; i < root.aios.length; i++) out.push({ picture: "cooler", name: root.realName(root.aios[i]), detail: (alike(root.aios, i) ? root.aioName(root.aios[i].key) + "  \u00b7  " : "") + "LCD screen + pump", made: root.aios[i].name, heat: root.aios.length === 1 ? "liquid" : "", cooler: root.aios[i].key, open: "aio" })
        for(i = 0; i < root.bars.length; i++) out.push({ picture: "panel", name: root.realName(root.bars[i]), detail: (alike(root.bars, i) ? root.barName(root.bars[i].key) + "  \u00b7  " : "") + root.screenSize(root.bars[i]) + " LCD panel", made: root.bars[i].name, cooler: root.bars[i].key, open: "screens" })
        for(i = 0; i < app.devices.length; i++) {
            var d = app.devices[i]
            var card = { picture: root.pictureOf(d), name: d.name, detail: d.leds + (d.leds === 1 ? " LED" : " LEDs") + "  \u00b7  " + root.lightsOf(i), light: app.isOn && root.showsLook(i), made: d.name === d.title ? d.name : d.name + "  \u00b7  " + d.title, heat: d.kind === "gpu" ? "gpu" : d.kind === "board" ? "vrm" : "", device: d.index, findable: d.findable }
            if(card.picture === "fans") out.splice(fans++, 0, card); else out.push(card)
        }
        return out
    }
    /* Two of the same: their names don't tell them apart */
    function alike(list, at) { return list.some(function(c, i) { return i !== at && c.name === list[at].name }) }

    /* What keeps some lights from working, and what to do about it. It goes
       away by itself once that is solved */
    Timer { interval: 5000; repeat: true; running: page.visible && app.notices.length > 0; onTriggered: app.refreshNotices() }
    Card {
        id: problems
        objectName: "problems"
        visible: app.notices.length > 0
        Layout.fillWidth: true
        implicitHeight: lines.implicitHeight + px(26)
        ColumnLayout {
            id: lines
            anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: px(22); anchors.rightMargin: px(18)
            spacing: 0
            Repeater {
                model: app.notices
                RowLayout {
                    id: line
                    property bool pressed: false
                    Layout.fillWidth: true
                    Layout.topMargin: px(8); Layout.bottomMargin: px(8)
                    spacing: px(18)
                    Icon { path: icons.alert; size: px(26); color: theme.warn }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.text; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText; lineHeight: 1.15 }
                    Btn { visible: modelData.action !== ""; enabled: !line.pressed; implicitHeight: px(42); text: modelData.action; onClicked: { line.pressed = true; again.restart(); app.runNotice(modelData.text) } }
                    Timer { id: again; interval: 4000; onTriggered: line.pressed = false }
                }
            }
        }
    }

    /* Nothing yet and still looking: placeholder cards */
    GridLayout {
        visible: root.scanShown && page.parts.length === 0
        Layout.fillWidth: true
        columns: cards.fit
        columnSpacing: theme.gap; rowSpacing: theme.gap
        Repeater {
            model: 6
            Shimmer { Layout.fillWidth: true; implicitHeight: px(218); radius: theme.rHero; opacity: 1 - index * 0.12 }
        }
    }

    Card {
        visible: page.parts.length > 0
        Layout.fillWidth: true
        implicitHeight: Math.max(cards.y + cards.implicitHeight + px(15), page.room - y - (extra.visible ? extra.implicitHeight + page.spacing : 0))
        PanelHead {
            id: head
            text: "Connected Devices"
            Btn { text: "Add Device"; icon: icons.plus; implicitHeight: px(38); onClicked: root.addDevice() }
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
                HardwareCard { Layout.fillWidth: true; Layout.preferredWidth: px(358); implicitHeight: px(218); tall: true; part: page.parts[index] || null }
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
        second: "Add Device"
        onSecondActed: root.addDevice()
    }

    PeripheralsCard { id: extra; objectName: "peripherals"; Layout.fillWidth: true }
}
