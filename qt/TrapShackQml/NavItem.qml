import QtQuick
import QtQuick.Layouts

Rectangle {
    id: item
    property string label
    property string icon
    property string page
    property string badge: ""
    readonly property bool active: root.page === page || root.page.indexOf(page + "-") === 0

    Layout.fillWidth: true
    implicitHeight: 44
    radius: 12
    color: mouse.containsMouse && !active ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
    border.color: active ? theme.tint(0.38) : "transparent"
    border.width: 1

    /* Lit from the left in the accent */
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        visible: item.active
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: theme.tint(0.30) }
            GradientStop { position: 1.0; color: theme.tint(0.03) }
        }
    }

    Behavior on color { ColorAnimation { duration: 120 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 12
        Icon { path: item.icon; size: 20; color: item.active ? theme.accent : theme.text2 }
        Text {
            Layout.fillWidth: true
            text: item.label
            color: item.active ? theme.text : theme.text2
            font.family: theme.body; font.pixelSize: 14
            font.weight: item.active ? Font.DemiBold : Font.Medium
        }
        Rectangle {
            visible: item.badge !== ""
            implicitWidth: badgeText.implicitWidth + 14; implicitHeight: 20; radius: 10
            color: Qt.rgba(1, 1, 1, 0.08)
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
}
