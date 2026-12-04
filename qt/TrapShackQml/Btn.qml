import QtQuick
import QtQuick.Layouts

Rectangle {
    id: btn
    property string text
    property string icon: ""
    property string variant: "secondary"   // primary | secondary | ghost | danger
    signal clicked()

    readonly property bool bright: (0.2126 * theme.accent.r + 0.7152 * theme.accent.g + 0.0722 * theme.accent.b) > 0.6
    readonly property color ink: variant === "primary" ? (bright ? "#0A0A0E" : "#FFFFFF")
                               : variant === "danger"  ? "#F87171"
                               : variant === "ghost"   ? (mouse.containsMouse ? theme.text : theme.text2)
                               : theme.text

    implicitHeight: 40
    implicitWidth: row.implicitWidth + (btn.text === "" ? 22 : 30)
    radius: 11
    color: variant === "primary" ? theme.accent
         : variant === "danger"  ? (mouse.containsMouse ? Qt.rgba(0.97, 0.44, 0.44, 0.14) : Qt.rgba(0.97, 0.44, 0.44, 0.07))
         : variant === "ghost"   ? (mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.05) : "transparent")
         : (mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.05))
    border.color: variant === "secondary" ? (mouse.containsMouse ? theme.lineHi : theme.line)
                : variant === "danger" ? Qt.rgba(0.97, 0.44, 0.44, 0.25) : "transparent"
    border.width: 1
    scale: mouse.pressed ? 0.97 : 1.0
    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on scale { NumberAnimation { duration: 90 } }

    /* Primary: a light top edge and a hover lift */
    Rectangle {
        visible: btn.variant === "primary"
        anchors.fill: parent; radius: parent.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, mouse.containsMouse ? 0.22 : 0.14) }
            GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0) }
        }
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Icon { visible: btn.icon !== ""; path: btn.icon; size: 16; stroke: 2; color: btn.ink }
        Text {
            visible: btn.text !== ""
            text: btn.text
            color: btn.ink
            font.family: theme.body; font.pixelSize: 13.5; font.weight: Font.DemiBold
        }
    }

    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
}
