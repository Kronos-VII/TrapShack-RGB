import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The pages, down the left; under them the background service and the
   version. Narrow windows show the pages as icons. Its top drags the window */
Item {
    id: side
    readonly property bool compact: root.width < 960
    width: compact ? 72 : 240

    function opens(p) { return root.page === p || root.page.indexOf(p + "-") === 0 }

    Row {
        x: side.compact ? (side.width - 48) / 2 : 32
        y: side.compact ? 24 : 28
        spacing: 12
        LogoMark { width: side.compact ? 48 : 64; height: width }
        Column {
            visible: !side.compact
            anchors.verticalCenter: parent.verticalCenter
            spacing: -4
            Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 23; font.weight: Font.Bold }
            Text { text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: 23; font.weight: Font.Bold }
        }
    }

    ColumnLayout {
        anchors.left: parent.left; anchors.right: parent.right
        anchors.leftMargin: side.compact ? 12 : 16; anchors.rightMargin: side.compact ? 12 : 14
        y: side.compact ? 96 : 122
        spacing: 6
        Repeater { model: root.sidePages; NavItem { } }
    }

    /* The background service, as it is now */
    Item {
        id: service
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 84
        readonly property string words: !app.serviceOn ? "Service off" : app.healthText !== "" ? "Needs a look" : "Service Active"
        readonly property color shade: !app.serviceOn ? theme.muted : app.healthText !== "" ? theme.warn : theme.good
        Rectangle { id: dot; x: side.compact ? (parent.width - 10) / 2 : 34; y: 20; width: 10; height: 10; radius: 5; color: service.shade }
        Text { visible: !side.compact; x: 54; anchors.verticalCenter: dot.verticalCenter; text: service.words; color: theme.text; font.family: theme.body; font.pixelSize: 14 }
        Text { visible: !side.compact; x: 34; y: 40; width: parent.width - 46; text: app.version; color: theme.text2; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight }
        Clickable { id: sm; name: service.words; round: theme.r; anchors.fill: parent; anchors.margins: 6; onClicked: root.openSettings("service") }
        Tip { visible: sm.containsMouse; text: side.compact ? service.words + "  \u00b7  " + app.version : "What runs when the app is closed"; delay: 500 }
    }

    component NavItem: Item {
        id: nav
        readonly property bool active: side.opens(modelData.page)
        Layout.fillWidth: true
        implicitHeight: 48
        Surface { visible: nav.active; look: SurfaceArt.Nav; radius: 8 }
        Rectangle { anchors.fill: parent; radius: 8; color: theme.hover; visible: !nav.active && nm.containsMouse }
        Icon {
            x: side.compact ? (parent.width - size) / 2 : 22
            anchors.verticalCenter: parent.verticalCenter
            path: modelData.icon; size: 25; stroke: 1.5
            color: nav.active || nm.containsMouse ? theme.text : theme.soft
        }
        Text {
            visible: !side.compact
            x: 62; width: parent.width - x - 4; anchors.verticalCenter: parent.verticalCenter
            text: modelData.label
            color: nav.active || nm.containsMouse ? theme.text : theme.soft
            font.family: theme.body; font.pixelSize: 16; font.weight: Font.DemiBold
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 13
        }
        Clickable { id: nm; name: modelData.label; round: 8; anchors.fill: parent; onClicked: root.go(modelData.page) }
        Tip { visible: side.compact && nm.containsMouse; text: modelData.label; delay: 300 }
    }
}
