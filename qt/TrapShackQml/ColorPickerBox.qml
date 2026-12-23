import QtQuick
import TrapShack 1.0

/* A ring of hues round a square of saturation and brightness.
   Set `value` from outside; `picked(color)` fires while dragging */
Item {
    id: box
    property color value: "#FF0000"
    property bool dragging: false
    property real h: 0
    property real s: 1
    property real v: 1
    signal picked(color c)
    implicitWidth: px(197); implicitHeight: width

    function sync() {
        if(dragging) return
        if(value.hsvHue >= 0) h = value.hsvHue
        s = value.hsvSaturation
        v = value.hsvValue
    }
    onValueChanged: sync()
    Component.onCompleted: sync()

    readonly property real side: Math.min(width, height)
    readonly property real square: side * 0.452
    readonly property real corner: (side - square) / 2

    ColorWheel { width: box.side; height: box.side; hue: box.h }
    Knob { cx: box.side / 2 + Math.cos(box.h * 2 * Math.PI) * box.side * 0.4325; cy: box.side / 2 - Math.sin(box.h * 2 * Math.PI) * box.side * 0.4325; size: px(25); color: app.hsv(box.h, 1, 1) }
    Knob { cx: box.corner + box.s * box.square; cy: box.corner + (1 - box.v) * box.square; size: px(15); color: app.hsv(box.h, box.s, box.v) }

    MouseArea {
        width: box.side; height: box.side
        cursorShape: Qt.CrossCursor
        property bool ring: false       /* what this drag started on */
        function at(m) {
            var x = m.x - box.side / 2, y = box.side / 2 - m.y
            if(ring) {
                var turn = Math.atan2(y, x) / (2 * Math.PI)
                box.h = Math.min(0.999, turn < 0 ? turn + 1 : turn)
                if(box.s < 0.05) box.s = 1
                if(box.v < 0.05) box.v = 1
            } else {
                box.s = Math.max(0, Math.min(1, (m.x - box.corner) / box.square))
                box.v = Math.max(0, Math.min(1, 1 - (m.y - box.corner) / box.square))
            }
            box.picked(app.hsv(box.h, box.s, box.v))
        }
        onPressed: (m) => { ring = Math.hypot(m.x - box.side / 2, m.y - box.side / 2) > box.side * 0.345; box.dragging = true; at(m) }
        onPositionChanged: (m) => { if(pressed) at(m) }
        onReleased: box.dragging = false
        onCanceled: box.dragging = false
    }

    component Knob: Rectangle {
        property real cx
        property real cy
        property real size
        width: size; height: size; radius: size / 2
        x: cx - size / 2; y: cy - size / 2
        border.color: "#FFFFFF"; border.width: Math.max(2, px(3))
    }
}
