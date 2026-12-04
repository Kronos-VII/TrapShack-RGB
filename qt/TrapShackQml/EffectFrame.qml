import QtQuick
import TrapShack 1.0

/* A live effect in a glassy frame: black base, light sheen on top,
   soft shade at the bottom, hairline edge. Used everywhere a look shows */
Item {
    id: frame
    property alias effect: preview.effect
    property alias color: preview.color
    property alias brightness: preview.brightness
    property alias speed: preview.speed
    property alias animate: preview.animate
    property real radius: 14

    Rectangle { anchors.fill: parent; radius: frame.radius; color: "#000000" }
    EffectPreview { id: preview; anchors.fill: parent; anchors.margins: 1; radius: Math.max(0, frame.radius - 1) }

    Rectangle {
        anchors.fill: parent; radius: frame.radius
        gradient: Gradient {
            GradientStop { position: 0.0;  color: Qt.rgba(1, 1, 1, 0.12) }
            GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.02) }
            GradientStop { position: 0.7;  color: Qt.rgba(0, 0, 0, 0) }
            GradientStop { position: 1.0;  color: Qt.rgba(0, 0, 0, 0.26) }
        }
    }
    Rectangle { anchors.fill: parent; radius: frame.radius; color: "transparent"; border.color: Qt.rgba(1, 1, 1, 0.07) }
}
