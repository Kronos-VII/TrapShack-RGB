import QtQuick
import QtQuick.Shapes

/* A soft round glow that drifts slowly between two points */
Shape {
    id: glow
    property real size: 800
    property color tint: "red"
    property real strength: 0.06
    property real fromX: 0
    property real toX: 0
    property real fromY: 0
    property real toY: 0
    property int duration: 30000
    width: size; height: size
    preferredRendererType: Shape.GeometryRenderer

    ShapePath {
        strokeColor: "transparent"
        fillGradient: RadialGradient {
            centerX: glow.size / 2; centerY: glow.size / 2; centerRadius: glow.size / 2
            focalX: centerX; focalY: centerY
            GradientStop { position: 0.0; color: Qt.rgba(glow.tint.r, glow.tint.g, glow.tint.b, glow.strength) }
            GradientStop { position: 0.5; color: Qt.rgba(glow.tint.r, glow.tint.g, glow.tint.b, glow.strength * 0.4) }
            GradientStop { position: 1.0; color: Qt.rgba(glow.tint.r, glow.tint.g, glow.tint.b, 0) }
        }
        PathAngleArc { centerX: glow.size / 2; centerY: glow.size / 2; radiusX: glow.size / 2; radiusY: glow.size / 2; startAngle: 0; sweepAngle: 360 }
    }

    /* Slow drift on a light timer (about 12 steps a second) instead of
       every frame: it moves a few pixels a second, so it looks the same
       and the app stays idle-cheap */
    readonly property bool moving: visible && (fromX !== toX || fromY !== toY) && Qt.application.state === Qt.ApplicationActive
    property real t: 0
    Timer { interval: 80; repeat: true; running: glow.moving; onTriggered: glow.t += interval }
    readonly property real px: 0.5 - 0.5 * Math.cos(2 * Math.PI * t / (2 * duration))
    readonly property real py: 0.5 - 0.5 * Math.cos(2 * Math.PI * t / (1.6 * duration))
    x: fromX + (toX - fromX) * px
    y: fromY + (toY - fromY) * py
}
