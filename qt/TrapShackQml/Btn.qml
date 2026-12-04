import QtQuick
import QtQuick.Layouts

Rectangle {
    id: btn
    property string text
    property string icon: ""
    property string variant: "secondary"   // primary | secondary | ghost | light
    signal clicked()

    implicitHeight: 42
    implicitWidth: row.implicitWidth + 32
    radius: 12
    color: variant === "primary" ? (mouse.containsMouse ? Qt.lighter(theme.accent, 1.12) : theme.accent)
         : variant === "light"   ? (mouse.containsMouse ? "#FFFFFF" : "#EDEDF2")
         : variant === "ghost"   ? (mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
         : (mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(1, 1, 1, 0.06))
    border.color: variant === "secondary" ? Qt.rgba(1, 1, 1, mouse.containsMouse ? 0.2 : 0.11) : "transparent"
    border.width: 1
    scale: mouse.pressed ? 0.97 : 1.0
    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on scale { NumberAnimation { duration: 90 } }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Icon {
            visible: btn.icon !== ""
            path: btn.icon; size: 16; stroke: 2
            color: btn.variant === "light" ? "#0A0A0E" : "#FFFFFF"
        }
        Text {
            text: btn.text
            color: btn.variant === "light" ? "#0A0A0E" : (btn.variant === "ghost" ? theme.text2 : "#FFFFFF")
            font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold
        }
    }

    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
}
