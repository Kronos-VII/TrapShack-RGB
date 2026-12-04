import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Item {
    id: item
    property string label
    property string icon
    property string page
    property string badge: ""
    readonly property bool active: root.page === page || root.page.indexOf(page + "-") === 0

    Layout.fillWidth: true
    implicitHeight: 42

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: item.active ? Qt.rgba(1, 1, 1, 0.07) : (mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.035) : "transparent")
        border.color: item.active ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
        Behavior on color { ColorAnimation { duration: 140 } }
    }

    /* The active marker: a short accent bar with a soft halo */
    Rectangle {
        x: -14; anchors.verticalCenter: parent.verticalCenter
        width: 10; height: item.active ? 26 : 0; radius: 5
        color: theme.tint(0.18)
        Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    }
    Rectangle {
        x: -12; anchors.verticalCenter: parent.verticalCenter
        width: 4; height: item.active ? 20 : 0; radius: 2
        color: theme.accent
        Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.compact ? 10 : 12
        anchors.rightMargin: 10
        spacing: 12
        Icon { path: item.icon; size: 19; stroke: 1.7; color: item.active ? theme.accent : (mouse.containsMouse ? theme.text : theme.text2) }
        Text {
            Layout.fillWidth: true
            visible: !root.compact
            text: item.label
            color: item.active || mouse.containsMouse ? theme.text : theme.text2
            font.family: theme.body; font.pixelSize: 14
            font.weight: item.active ? Font.DemiBold : Font.Medium
        }
        Rectangle {
            visible: item.badge !== "" && !root.compact
            implicitWidth: Math.max(20, badgeText.implicitWidth + 12); implicitHeight: 20; radius: 10
            color: Qt.rgba(1, 1, 1, 0.07)
            Text { id: badgeText; anchors.centerIn: parent; text: item.badge; color: theme.text2; font.family: theme.body; font.pixelSize: 11; font.weight: Font.DemiBold }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.go(item.page)
    }

    ToolTip.visible: root.compact && mouse.containsMouse
    ToolTip.text: item.label
    ToolTip.delay: 300
}
