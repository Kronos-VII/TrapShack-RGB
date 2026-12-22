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
        x: side.compact ? (side.width - 44) / 2 : 24
        y: side.compact ? 20 : 22
        spacing: 12
        LogoMark { width: side.compact ? 44 : 52; height: width }
        Column {
            visible: !side.compact
            anchors.verticalCenter: parent.verticalCenter
            spacing: -3
            Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 19; font.weight: Font.Bold }
            Text { text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: 19; font.weight: Font.Bold }
        }
    }

    ColumnLayout {
        anchors.left: parent.left; anchors.right: parent.right
        anchors.leftMargin: 12; anchors.rightMargin: 12
        y: side.compact ? 84 : 98
        spacing: 4
        Repeater { model: root.sidePages; NavItem { } }
    }

    /* The background service, as it is now */
    Item {
        id: service
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 84
        readonly property string words: !app.serviceOn ? "Service off" : app.healthText !== "" ? "Needs a look" : "Service Active"
        readonly property color shade: !app.serviceOn ? theme.muted : app.healthText !== "" ? theme.warn : theme.good
        Rectangle { id: dot; x: side.compact ? (parent.width - 8) / 2 : 28; y: 22; width: 8; height: 8; radius: 4; color: service.shade }
        Text { visible: !side.compact; x: 46; anchors.verticalCenter: dot.verticalCenter; text: service.words; color: theme.text; font.family: theme.body; font.pixelSize: 13 }
        Text { visible: !side.compact; x: 28; y: 42; width: parent.width - 40; text: app.version; color: theme.text2; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
        Clickable { id: sm; name: service.words; round: theme.r; anchors.fill: parent; anchors.margins: 6; onClicked: root.openSettings("service") }
        Tip { visible: sm.containsMouse; text: side.compact ? service.words + "  \u00b7  " + app.version : "What runs when the app is closed"; delay: 500 }
    }

    component NavItem: Item {
        id: nav
        readonly property bool active: side.opens(modelData.page)
        Layout.fillWidth: true
        implicitHeight: 42
        Surface { visible: opacity > 0; opacity: nav.active ? 1 : 0; look: SurfaceArt.Nav; Behavior on opacity { NumberAnimation { duration: theme.move } } }
        Rectangle { anchors.fill: parent; radius: theme.r; color: nm.containsMouse && !nav.active ? theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: theme.quick } } }
        Rectangle { x: 0; anchors.verticalCenter: parent.verticalCenter; width: 3; height: nav.active ? 20 : 0; radius: 1.5; color: theme.accent; Behavior on height { NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } } }
        Icon {
            x: side.compact ? (parent.width - size) / 2 : 16
            anchors.verticalCenter: parent.verticalCenter
            path: modelData.icon; size: 20; stroke: 1.7
            color: nav.active || nm.containsMouse ? theme.text : theme.soft
        }
        Text {
            visible: !side.compact
            x: 48; width: parent.width - x - 4; anchors.verticalCenter: parent.verticalCenter
            text: modelData.label
            color: nav.active || nm.containsMouse ? theme.text : theme.soft
            font.family: theme.body; font.pixelSize: 14; font.weight: nav.active ? Font.DemiBold : Font.Medium
            elide: Text.ElideRight
        }
        Clickable { id: nm; name: modelData.label; round: theme.r; anchors.fill: parent; onClicked: root.go(modelData.page) }
        Tip { visible: side.compact && nm.containsMouse; text: modelData.label; delay: 300 }
    }
}
