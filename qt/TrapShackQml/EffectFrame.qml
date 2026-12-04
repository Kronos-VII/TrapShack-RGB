import QtQuick
import TrapShack 1.0

/* An effect, drawn clean: a glossy orb when the frame is round,
   a soft light bar when it's a rectangle */
Item {
    id: frame
    property alias effect: swatch.effect
    property alias color: swatch.color
    property alias brightness: swatch.brightness
    property alias speed: swatch.speed
    property alias animate: swatch.animate
    property alias glow: swatch.glow
    property real radius: 14

    EffectSwatch {
        id: swatch
        anchors.fill: parent
        orb: frame.radius * 2 >= Math.min(frame.width, frame.height) - 1
        corner: frame.radius
    }
}
