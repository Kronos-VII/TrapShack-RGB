import QtQuick
import QtQuick.Layouts

/* One page in the side menu. The current one sits on a lighter ground with
   a thin accent bar at its edge */
Item {
    id: item
    property string label
    property string icon
    property string page
    property string badge: ""
    property int shortcut: 0
    readonly property bool active: root.page === page || root.page.indexOf(page + "-") === 0
    readonly property bool wide: menu.expanded

    Layout.fillWidth: true
    Layout.leftMargin: 8; Layout.rightMargin: 8
    implicitHeight: 40

    activeFocusOnTab: true
    Keys.onSpacePressed: root.go(item.page)
    Keys.onReturnPressed: root.go(item.page)
    Accessible.role: Accessible.PageTab
    Accessible.name: item.label
    Accessible.selected: item.active
    Accessible.onPressAction: root.go(item.page)

    Rectangle {
        anchors.fill: parent
        radius: theme.r
        color: item.active ? theme.bg2 : (m.containsMouse ? theme.bg1 : "transparent")
    }
    Rectangle {
        visible: item.active
        x: 0; width: 2; height: 20; anchors.verticalCenter: parent.verticalCenter
        color: theme.accent
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: item.wide ? 16 : 0
        anchors.rightMargin: item.wide ? 12 : 0
        spacing: 12
        Icon {
            Layout.alignment: item.wide ? Qt.AlignVCenter : Qt.AlignCenter
            path: item.icon; size: 18; stroke: 1.8
            color: item.active || m.containsMouse ? theme.text : theme.text2
        }
        Text {
            visible: item.wide
            Layout.fillWidth: true
            text: item.label
            color: item.active || m.containsMouse ? theme.text : theme.text2
            font.family: theme.body; font.pixelSize: 14; font.weight: item.active ? Font.DemiBold : Font.Normal
        }
        Text {
            visible: item.wide && item.badge !== ""
            text: item.badge
            color: theme.muted
            font.family: theme.mono; font.pixelSize: 12
        }
    }

    FocusRing { round: theme.r }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go(item.page) }
    Tip { visible: m.containsMouse && (!item.wide || item.shortcut > 0); text: item.label + (item.shortcut > 0 ? "  (Ctrl+" + item.shortcut + ")" : ""); delay: 300 }
}
