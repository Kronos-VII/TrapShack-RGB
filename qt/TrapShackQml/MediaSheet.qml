import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* A picture or GIF that was just picked: how it will look, whether your
   readings go over it, and one button that puts it on the screen. It opens
   by itself, wherever the file came from */
Sheet {
    id: sheet
    property var desk
    property var ed
    objectName: "mediaSheet"
    readonly property string kind: now && now.gif ? "GIF" : "Picture"
    readonly property string place: desk.screenOnly ? "Display" : "Cooler"
    title: "Your " + kind
    subtitle: now ? now.name : ""

    /* Kept while it is made ready, after the desk has let go of it: { pick, at } */
    property var going: null
    readonly property var now: desk.pick || (going ? going.pick : null)
    readonly property rect at: desk.pick ? (screens.revision >= 0 ? screens.placed(desk.key) : Qt.rect(0, 0, 1, 1)) : going ? going.at : Qt.rect(0, 0, 1, 1)
    readonly property bool bar: desk.panelWidth > desk.panelHeight * 2
    readonly property real k: Math.min(px(bar ? 860 : 480) / desk.panelWidth, px(bar ? 230 : 380) / desk.panelHeight)
    panelWidth: px(bar ? 922 : 980)

    Connections { target: sheet.desk; function onPickChanged() {
        if(sheet.desk.pick) { sheet.going = null; sheet.open() }
        else if(!sheet.going) sheet.close()
    }  }
    onClosed: { going = null; if(desk.pick) desk.dropPick() }

    function put() {
        var pick = desk.pick, on = desk.screenUsable
        going = { pick: pick, at: at, on: on, sent: true }
        desk.sendPick()
        if(screens.preparing < 0) finish()
    }
    function finish() {
        if(!going) return
        if(going.sent) app.toast(going.on ? "Your " + kind + " is on its way to the " + place.toLowerCase() : "Your " + kind + " is kept for when the screen is on")
        close()
    }
    Connections {
        target: screens
        enabled: sheet.going !== null
        function onPreparingChanged() { if(screens.preparing < 0) Qt.callLater(sheet.finish) }
        function onFailed() { if(sheet.going) sheet.going.sent = false }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: sheet.bar ? 1 : 2
        columnSpacing: px(28); rowSpacing: px(20)

        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
            spacing: px(8)
            Rectangle {
                id: glass
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: sheet.desk.panelWidth * sheet.k; implicitHeight: sheet.desk.panelHeight * sheet.k
                color: "#000000"
                Item {
                    anchors.fill: parent; clip: true
                    Image { anchors.fill: parent; cache: false; smooth: true; mipmap: true; source: sheet.desk.pick ? "image://screens/chosen/" + sheet.desk.key + "/" + screens.revision : "" }
                    AnimatedImage {
                        visible: sheet.now !== null && sheet.now.gif === true
                        x: sheet.at.x * parent.width; y: sheet.at.y * parent.height; width: sheet.at.width * parent.width; height: sheet.at.height * parent.height
                        playing: visible && root.inFront; cache: false
                        source: visible ? sheet.now.url : ""
                    }
                    Image { visible: sheet.now !== null && sheet.now.behind === true; anchors.fill: parent; cache: false; smooth: true; mipmap: true; source: visible ? sheet.desk.overSource : "" }
                }
                MouseArea {
                    property real lastX: 0
                    property real lastY: 0
                    anchors.fill: parent
                    enabled: sheet.desk.pick !== null
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    onPressed: (m) => { lastX = m.x; lastY = m.y }
                    onPositionChanged: (m) => { screens.move(sheet.desk.key, (m.x - lastX) / width, (m.y - lastY) / height); lastX = m.x; lastY = m.y }
                    onWheel: (w) => sheet.desk.enlarge(Math.max(1, Math.min(4, sheet.desk.zoom + w.angleDelta.y / 1200)))
                }
                Rectangle { anchors.fill: parent; anchors.margins: -1; color: "transparent"; border.color: theme.lineHi }
            }
            Text { Layout.alignment: Qt.AlignHCenter; text: "Drag to move it, scroll to zoom"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        }

        ColumnLayout {
            Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
            enabled: sheet.desk.pick !== null
            spacing: px(12)
            Text { text: "What to Show"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
            RowLayout {
                Layout.fillWidth: true
                spacing: px(12)
                Way { title: "Only the " + sheet.kind; words: "It fills the screen"; icon: sheet.kind === "GIF" ? icons.gif : icons.picture; behind: false }
                Way { title: "With My Readings"; words: "Your layout goes on top"; icon: icons.temp; behind: true }
            }
            Text { Layout.topMargin: px(6); text: "How It Fits"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
            Segmented {
                small: true
                options: [ { text: "Fill", value: "cover" }, { text: "Show It All", value: "contain" }, { text: "Blurred Sides", value: "blur" } ]
                current: sheet.desk.fit
                onPicked: (v) => sheet.desk.setFit(v)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: px(14)
                Text { text: "Zoom"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText }
                AccentSlider {
                    id: zoom
                    Layout.fillWidth: true
                    from: 1; to: 4; stepSize: 0
                    Accessible.name: "Zoom"
                    onMoved: sheet.desk.enlarge(value)
                    Binding on value { when: !zoom.pressed; value: sheet.desk.zoom }
                }
            }
        }
    }

    /* Why it can't go on the screen yet, with what helps */
    RowLayout {
        visible: sheet.desk.blocked !== "" && sheet.going === null
        Layout.fillWidth: true
        spacing: px(14)
        Icon { path: icons.alert; size: px(22); color: theme.warn }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: sheet.desk.blocked; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        Btn { visible: !sheet.desk.controlled && sheet.desk.switchable; text: "Turn On TrapShack Control"; onClicked: sheet.desk.control(true) }
        Btn { visible: sheet.desk.armouryHolds; text: "Pause Armoury Crate"; onClicked: screens.pauseArmoury(sheet.desk.key, true) }
    }
    RowLayout {
        visible: sheet.going !== null
        Layout.fillWidth: true
        spacing: px(14)
        Text { text: "Making your GIF fit the screen"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: px(8); radius: height / 2; color: theme.lift
            Rectangle { width: parent.width * Math.max(0, screens.preparing) / 100; height: parent.height; radius: height / 2; color: theme.accent }
        }
        Text { Layout.preferredWidth: px(50); horizontalAlignment: Text.AlignRight; text: Math.max(0, screens.preparing) + " %"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText; font.features: { "tnum": 1 } }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: px(12)
        Btn { text: "Choose Another"; icon: icons.folder; enabled: sheet.desk.pick !== null; onClicked: sheet.desk.pickFile(screens.browse(sheet.kind === "GIF" ? "gif" : "picture")) }
        Item { Layout.fillWidth: true }
        Btn { text: "Cancel"; variant: "ghost"; visible: sheet.going === null; onClicked: sheet.close() }
        Btn {
            objectName: "putOnScreen"
            readonly property bool later: !sheet.desk.screenUsable && sheet.desk.pick !== null && sheet.desk.pick.behind === true
            variant: "primary"; icon: icons.check; implicitHeight: px(46)
            text: later ? "Keep It for Later" : "Apply to " + sheet.place
            enabled: sheet.desk.pick !== null && (sheet.desk.screenUsable || later) && !(sheet.desk.pick.gif && screens.preparing >= 0)
            onClicked: sheet.put()
        }
    }

    component Way: Item {
        id: way
        property string title
        property string words
        property string icon
        property bool behind
        readonly property bool on: sheet.now !== null && sheet.now.behind === behind
        Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: px(112)
        Surface { look: way.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: pm.containsMouse }
        Column {
            anchors.centerIn: parent; width: parent.width - px(16)
            spacing: px(3)
            Icon { anchors.horizontalCenter: parent.horizontalCenter; path: way.icon; size: px(34); stroke: 1.6; color: theme.text }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: way.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText; font.weight: Font.DemiBold }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: way.words; color: way.on ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: theme.fontTiny }
        }
        Clickable { id: pm; name: way.title; round: theme.rTile; anchors.fill: parent; onClicked: sheet.desk.withReadings(way.behind) }
    }
}
