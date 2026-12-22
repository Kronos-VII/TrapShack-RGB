import QtQuick
import QtQuick.Layouts

/* One zone's LEDs in their real shape: a strip, a ring, a grid
   (keyboards and panels) or a single light. `leds` is every LED's
   colour on the device; the zone picks its own from `start` */
Item {
    id: zone
    property var info
    property var leds: []
    readonly property string shape: info ? info.shape : "linear"
    readonly property int count: info ? info.count : 0
    readonly property int start: info ? info.start : 0
    /* Painting: press and drag across lights to colour them */
    property bool painting: false
    signal paint(int led)
    function ledAt(x, y) {
        var box = shape === "linear" ? strip : shape === "ring" ? ring : shape === "matrix" ? grid : single
        var p = zone.mapToItem(box, x, y)
        if(box === single) return (p.x >= 0 && p.y >= 0 && p.x <= single.width && p.y <= single.height) ? start : -1
        var hit = box.childAt(p.x, p.y)
        return (hit && hit.ledIndex !== undefined) ? hit.ledIndex : -1
    }
    property int lastPainted: -1
    function led(i) { var c = leds[start + i]; return (!c || c === "#000000") ? theme.bg2 : c }

    implicitHeight: shape === "ring" ? px(218) : shape === "matrix" ? grid.implicitHeight : shape === "single" ? px(82) : strip.implicitHeight

    /* Strip */
    Flow {
        id: strip
        visible: zone.shape === "linear"
        width: parent.width
        spacing: px(8)
        Repeater {
            model: zone.shape === "linear" ? zone.count : 0
            Rectangle {
                readonly property int ledIndex: zone.start + index
                width: zone.painting ? px(23) : px(18); height: width; radius: width / 2
                color: zone.led(index)
                border.color: Qt.rgba(1, 1, 1, 0.10)
                Rectangle { anchors.centerIn: parent; width: px(28); height: px(28); radius: px(14); z: -1; color: zone.led(index); opacity: 0.18 }
            }
        }
    }

    /* Ring */
    Item {
        id: ring
        visible: zone.shape === "ring"
        anchors.horizontalCenter: parent.horizontalCenter
        width: px(218); height: px(218)
        Rectangle { anchors.centerIn: parent; width: px(143); height: px(143); radius: px(72); color: theme.bg0; border.color: theme.line }
        Repeater {
            model: zone.shape === "ring" ? zone.count : 0
            Rectangle {
                readonly property int ledIndex: zone.start + index
                readonly property real a: 2 * Math.PI * index / zone.count - Math.PI / 2
                width: Math.max(px(8), Math.min(px(20), 420 / zone.count)); height: width; radius: width / 2
                x: px(109) + Math.cos(a) * 72 - width / 2
                y: px(109) + Math.sin(a) * 72 - height / 2
                color: zone.led(index)
                border.color: Qt.rgba(1, 1, 1, 0.10)
            }
        }
    }

    /* Grid (keyboards, panels) */
    Grid {
        id: grid
        visible: zone.shape === "matrix"
        readonly property int cols: zone.info && zone.info.w ? zone.info.w : 1
        readonly property real cell: Math.max(8, Math.min(26, (zone.width - (cols - 1) * 4) / cols))
        columns: cols
        spacing: px(5)
        Repeater {
            model: zone.shape === "matrix" && zone.info.map ? zone.info.map : []
            Rectangle {
                readonly property int ledIndex: modelData >= 0 ? zone.start + modelData : -1
                width: grid.cell; height: grid.cell; radius: grid.cell * 0.22
                color: modelData >= 0 ? zone.led(modelData) : "transparent"
                border.color: modelData >= 0 ? Qt.rgba(1, 1, 1, 0.10) : "transparent"
            }
        }
    }

    /* Single */
    Rectangle {
        id: single
        visible: zone.shape === "single"
        width: px(61); height: px(61); radius: px(31)
        color: zone.led(0)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        Rectangle { anchors.centerIn: parent; width: px(82); height: px(82); radius: px(41); z: -1; color: zone.led(0); opacity: 0.18 }
    }

    MouseArea {
        anchors.fill: parent
        visible: zone.painting
        cursorShape: Qt.CrossCursor
        preventStealing: true
        function hit(x, y) { var i = zone.ledAt(x, y); if(i >= 0 && i !== zone.lastPainted) { zone.lastPainted = i; zone.paint(i) } }
        onPressed: (m) => { zone.lastPainted = -1; hit(m.x, m.y) }
        onPositionChanged: (m) => hit(m.x, m.y)
        onReleased: zone.lastPainted = -1
    }
}
