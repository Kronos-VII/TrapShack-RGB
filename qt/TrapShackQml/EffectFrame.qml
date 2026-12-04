import QtQuick
import TrapShack 1.0

/* A live effect in a glassy frame: black base, light sheen on top,
   soft shade at the bottom, hairline edge. Used everywhere a look shows */
Rectangle {
    id: frame
    property alias effect: preview.effect
    property alias color: preview.color
    property alias brightness: preview.brightness
    property alias speed: preview.speed
    property alias animate: preview.animate
    radius: 14
    color: "#000000"

    EffectPreview { id: preview; anchors.fill: parent; anchors.margins: 1; radius: frame.radius - 1 }

    Rectangle {
        anchors.fill: parent; radius: frame.radius
        gradient: Gradient {
            GradientStop { position: 0.0;  color: Qt.rgba(1, 1, 1, 0.16) }
            GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.02) }
            GradientStop { position: 0.7;  color: Qt.rgba(0, 0, 0, 0) }
            GradientStop { position: 1.0;  color: Qt.rgba(0, 0, 0, 0.28) }
        }
    }
    Rectangle { anchors.fill: parent; radius: frame.radius; color: "transparent"; border.color: Qt.rgba(1, 1, 1, 0.10) }
}
