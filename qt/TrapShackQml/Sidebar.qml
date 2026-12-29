import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The pages, down the left, under the name of the app; at the foot the
   background service and the version. Narrow windows show the pages as
   icons. Its top drags the window */
Item {
    id: side
    readonly property bool compact: root.width < root.unit * 1280
    width: compact ? px(84) : px(268)

    function opens(p) { return root.page === p || root.page.indexOf(p + "-") === 0 }

    ShellArt {
        visible: !side.compact
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: px(400)
        part: ShellArt.Side; accent: theme.bright; unit: root.unit
    }
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Qt.rgba(1, 1, 1, 0.17) }

    LogoArt {
        look: LogoArt.Badge; accent: theme.accent
        anchors.horizontalCenter: parent.horizontalCenter
        y: side.compact ? px(20) : px(26); width: side.compact ? px(52) : px(75); height: width
    }
    WordmarkArt {
        visible: !side.compact
        setting: WordmarkArt.Upright; accent: theme.accent
        anchors.horizontalCenter: parent.horizontalCenter
        y: px(112); width: px(200); height: px(60)
        Accessible.role: Accessible.Heading; Accessible.name: "TrapShack RGB"
    }
    Ray { visible: !side.compact; y: px(193) - height / 2; anchors.horizontalCenter: parent.horizontalCenter; width: px(196) }

    ColumnLayout {
        anchors.left: parent.left; anchors.right: parent.right
        anchors.leftMargin: side.compact ? px(12) : px(19); anchors.rightMargin: side.compact ? px(12) : px(15)
        y: side.compact ? px(98) : px(217)
        spacing: 0
        Repeater { model: root.sidePages; NavItem { } }
    }

    /* The background service, as it is now */
    Item {
        id: service
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.leftMargin: side.compact ? px(12) : px(25); anchors.rightMargin: side.compact ? px(12) : px(17); anchors.bottomMargin: px(23)
        height: side.compact ? px(48) : px(67)
        readonly property string words: !app.serviceOn ? "Service Off" : app.healthText !== "" ? "Needs a Look" : "Service Active"
        readonly property color shade: !app.serviceOn ? theme.muted : app.healthText !== "" ? theme.warn : theme.good
        Surface { look: SurfaceArt.Tile; radius: px(12); hovered: sm.containsMouse }
        Rectangle { x: side.compact ? (parent.width - width) / 2 : px(18); anchors.verticalCenter: side.compact ? parent.verticalCenter : words.verticalCenter; width: px(16); height: width; radius: width / 2; color: service.shade }
        Text { id: words; visible: !side.compact; x: px(48); y: px(11); text: service.words; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
        Text { visible: !side.compact; x: px(48); y: px(35); width: parent.width - px(92); text: app.version; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; elide: Text.ElideRight }
        Icon { visible: !side.compact; anchors.right: parent.right; anchors.rightMargin: px(11); anchors.verticalCenter: parent.verticalCenter; path: icons.info; size: px(26); stroke: 1.8; color: theme.text }
        Clickable { id: sm; name: service.words; round: px(12); anchors.fill: parent; onClicked: root.openSettings("service") }
        Tip { visible: sm.containsMouse; text: side.compact ? service.words + "  \u00b7  " + app.version : "What runs when the app is closed"; delay: 500 }
    }

    component NavItem: Item {
        id: nav
        readonly property bool active: side.opens(modelData.page)
        Layout.fillWidth: true
        implicitHeight: px(55.3)
        Item {
            anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
            height: px(50)
            Surface { visible: opacity > 0; opacity: nav.active ? 1 : 0; look: SurfaceArt.Bright; Behavior on opacity { NumberAnimation { duration: theme.move } } }
            Rectangle { anchors.fill: parent; radius: theme.r; color: nm.containsMouse && !nav.active ? theme.lift : "transparent"; Behavior on color { ColorAnimation { duration: theme.quick } } }
            Icon {
                x: side.compact ? (parent.width - size) / 2 : px(22)
                anchors.verticalCenter: parent.verticalCenter
                path: modelData.icon; size: px(32); stroke: 1.6
                color: "#FFFFFF"; opacity: nav.active || nm.containsMouse ? 1 : 0.94
            }
            Text {
                visible: !side.compact
                x: px(75); width: parent.width - x - px(6); anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: -1
                text: modelData.label
                color: "#FFFFFF"; opacity: nav.active || nm.containsMouse ? 1 : 0.94
                font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold; font.letterSpacing: -0.35
            }
            Clickable { id: nm; name: modelData.label; round: theme.r; anchors.fill: parent; onClicked: root.go(modelData.page) }
            Tip { visible: side.compact && nm.containsMouse; text: modelData.label; delay: 300 }
        }
    }
}
