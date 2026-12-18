import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The side menu: the mark, the pages, Settings at the foot. Narrow windows
   keep the icons only */
Rectangle {
    id: menu
    property bool expanded: true
    width: expanded ? 200 : 56
    Behavior on width { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }
    color: theme.bg0

    /* Its edge toward the pages */
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: theme.line }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 16; anchors.bottomMargin: 16
        spacing: 4

        LogoMark { Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 36; Layout.preferredHeight: 36; Layout.bottomMargin: 24 }

        SideItem { label: "Home";     icon: icons.home;    page: "home";     shortcut: 1 }
        SideItem { label: "Lighting"; icon: icons.effects; page: "lighting"; shortcut: 2 }
        SideItem { label: "Cooling";  icon: icons.fan;     page: "fans";     shortcut: 3 }
        SideItem { visible: screens.any; label: "Screens"; icon: icons.screen; page: "screens"; shortcut: 4 }
        SideItem { label: "Devices";  icon: icons.devices; page: "devices";  shortcut: 5; badge: app.deviceCount > 0 ? String(app.deviceCount) : "" }
        SideItem { label: "Temps";    icon: icons.temp;    page: "temps";    shortcut: 6 }

        Item { Layout.fillHeight: true }

        SideItem { label: "Settings"; icon: icons.settings; page: "settings" }
    }
}
