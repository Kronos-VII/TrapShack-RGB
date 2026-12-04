import QtQuick
import QtQuick.Shapes
import TrapShack 1.0

/* The look as a big glowing orb inside a brightness dial.
   Drag around the ring (or scroll) to change brightness */
Item {
    id: dial
    property real size: 260
    width: size; height: size
    readonly property real ring: size / 2 - 8
    readonly property real sweep: 270
    property bool dragging: false
    /* Hovering an effect elsewhere shows it here before you pick it */
    property int previewEffect: -1
    readonly property bool previewing: previewEffect >= 0 && previewEffect !== app.effect

    function setFromPoint(px, py) {
        var dx = px - width / 2, dy = py - height / 2
        var ang = Math.atan2(dy, dx) * 180 / Math.PI      // -180..180, 0 = right
        var a = (ang - 135 + 360) % 360                   // 0 at the start of the arc
        if(a > sweep) a = (a > sweep + (360 - sweep) / 2) ? 0 : sweep
        app.setBrightness(Math.round(a / sweep * 100))
    }

    /* Track and value arc */
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Qt.rgba(1, 1, 1, 0.07); strokeWidth: 6; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: dial.width / 2; centerY: dial.height / 2; radiusX: dial.ring; radiusY: dial.ring; startAngle: 135; sweepAngle: dial.sweep }
        }
        ShapePath {
            strokeColor: app.isOn ? theme.accent : theme.muted; strokeWidth: 6; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: dial.width / 2; centerY: dial.height / 2; radiusX: dial.ring; radiusY: dial.ring; startAngle: 135
                sweepAngle: Math.max(0.5, dial.sweep * shownBrightness.value / 100)
            }
        }
    }
    QtObject { id: shownBrightness; property real value: app.brightness; Behavior on value { NumberAnimation { duration: dial.dragging ? 0 : 400; easing.type: Easing.OutCubic } } }

    /* Knob */
    Rectangle {
        readonly property real a: (135 + dial.sweep * shownBrightness.value / 100) * Math.PI / 180
        width: 18; height: 18; radius: 9
        x: dial.width / 2 + Math.cos(a) * dial.ring - width / 2
        y: dial.height / 2 + Math.sin(a) * dial.ring - height / 2
        color: "#FFFFFF"
        border.color: Qt.rgba(0, 0, 0, 0.3)
        Rectangle { anchors.centerIn: parent; width: 6; height: 6; radius: 3; color: theme.accent }
    }

    EffectFrame {
        anchors.centerIn: parent
        width: dial.size - 44; height: width; radius: width / 2
        glow: true
        effect: dial.previewing ? dial.previewEffect : app.effect
        color: app.color
        brightness: dial.previewing ? 100 : (app.isOn ? Math.max(25, app.brightness) : 0)
        speed: dial.previewing ? 50 : app.speed
        animate: Qt.application.state === Qt.ApplicationActive
    }

    /* Brightness readout at the gap of the ring */
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: -2
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: dial.previewing ? "Preview" : app.brightness + "%"; color: theme.text; font.family: theme.display; font.pixelSize: 15; font.weight: Font.Bold; font.features: { "tnum": 1 } }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        /* Only the ring band reacts to dragging; the middle stays clickable-free */
        function onRing(mx, my) { var d = Math.hypot(mx - width / 2, my - height / 2); return d > dial.ring - 22 && d < dial.ring + 14 }
        onPressed: (m) => { if(onRing(m.x, m.y)) { dial.dragging = true; dial.setFromPoint(m.x, m.y) } else m.accepted = false }
        onPositionChanged: (m) => { if(dial.dragging) dial.setFromPoint(m.x, m.y) }
        onReleased: dial.dragging = false
        onWheel: (w) => app.setBrightness(Math.max(0, Math.min(100, app.brightness + (w.angleDelta.y > 0 ? 5 : -5))))
    }
}
