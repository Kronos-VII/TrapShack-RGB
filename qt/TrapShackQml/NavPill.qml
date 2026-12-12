import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* One tab in the navigation capsule. The current page is lit, its icon in the accent */
Rectangle {
    id: pill
    property string label
    property string icon
    property string page
    property string badge: ""
    /* In a narrow window only the current page keeps its name */
    property bool compact: false
    readonly property bool active: root.page === page || root.page.indexOf(page + "-") === 0

    /* Keyboard and screen readers: Tab reaches it, Space or Enter opens it */
    activeFocusOnTab: true
    Keys.onSpacePressed: root.go(pill.page)
    Keys.onReturnPressed: root.go(pill.page)
    Accessible.role: Accessible.PageTab
    Accessible.name: pill.label
    Accessible.selected: pill.active
    Accessible.onPressAction: root.go(pill.page)

    implicitHeight: 38
    implicitWidth: row.implicitWidth + 30
    radius: 19
    color: active ? Qt.rgba(1, 1, 1, 0.10) : (m.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : "transparent")
    Behavior on color { ColorAnimation { duration: 160 } }
    scale: m.pressed ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: 90 } }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Icon { path: pill.icon; size: 16; stroke: pill.active ? 2 : 1.8; color: pill.active ? theme.accent : (m.containsMouse ? theme.text : theme.text2) }
        Text {
            visible: !pill.compact || pill.active
            text: pill.label
            color: pill.active ? theme.text : (m.containsMouse ? theme.text : theme.text2)
            font.family: theme.body; font.pixelSize: 13; font.weight: pill.active ? Font.DemiBold : Font.Medium
        }
        Rectangle {
            visible: pill.badge !== ""
            implicitWidth: Math.max(18, bt.implicitWidth + 10); implicitHeight: 18; radius: 9
            color: Qt.rgba(1, 1, 1, 0.08)
            Text { id: bt; anchors.centerIn: parent; text: pill.badge; color: theme.text2; font.family: theme.body; font.pixelSize: 10; font.weight: Font.Bold }
        }
    }

    FocusRing { round: pill.radius }

    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go(pill.page) }
    property int shortcut: 0                /* Ctrl+number for this tab */
    Tip { visible: m.containsMouse && !pill.active; text: pill.label + (pill.shortcut > 0 ? "  (Ctrl+" + pill.shortcut + ")" : ""); delay: 300 }
}
