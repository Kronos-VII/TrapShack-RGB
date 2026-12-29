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
    /* The height it may use: its lights grow into it */
    property real room: px(82)
    /* Painting: press and drag across lights to colour them. A stroke starts, then colours lights as it goes */
    property bool painting: false
    signal stroke()
    signal paint(var lights)
    function ledAt(x, y) {
        var box = shape === "linear" ? strip : shape === "ring" ? ring : shape === "matrix" ? grid : single
        var p = zone.mapToItem(box, x, y)
        if(box === single) return (p.x >= 0 && p.y >= 0 && p.x <= single.width && p.y <= single.height) ? start : -1
        var hit = box.childAt(p.x, p.y)
        return (hit && hit.ledIndex !== undefined) ? hit.ledIndex : -1
    }
    property int lastPainted: -1
    function lit(i) { var c = leds[start + i]; return c !== undefined && c !== "#000000" }
    function led(i) { var c = leds[start + i]; return lit(i) ? c : theme.bg2 }

    implicitHeight: shape === "ring" ? ring.height : shape === "matrix" ? grid.implicitHeight : shape === "single" ? px(34) : strip.implicitHeight

    component Halo: Rectangle {
        anchors.centerIn: parent
        width: parent.width * 1.3; height: width; radius: width / 2; z: -1
        color: parent.color; opacity: 0.20
    }

    /* Strip, in even rows: the largest lights that fit */
    Grid {
        id: strip
        readonly property var fit: {
            for(var size = px(28); ; size -= 1) {
                var gap = Math.round(size * 0.6), most = Math.max(1, Math.floor((zone.width + gap) / (size + gap))), rows = Math.max(1, Math.ceil(zone.count / most))
                if(size <= px(12) || rows * (size + gap) - gap <= zone.room) return { size: size, gap: gap, columns: Math.max(1, Math.ceil(zone.count / rows)) }
            }
        }
        visible: zone.shape === "linear"
        anchors.horizontalCenter: parent.horizontalCenter
        columns: fit.columns
        rowSpacing: fit.gap
        columnSpacing: columns > 1 ? Math.min(fit.gap * 1.3, (zone.width - columns * fit.size) / (columns - 1)) : 0
        Repeater {
            model: zone.shape === "linear" ? zone.count : 0
            Rectangle {
                readonly property int ledIndex: zone.start + index
                width: strip.fit.size; height: width; radius: width / 2
                color: zone.led(index)
                border.color: Qt.rgba(1, 1, 1, 0.10)
                Halo { }
                Image { visible: zone.lit(index); anchors.fill: parent; source: "qrc:/images/ui/glint.png"; smooth: true }
            }
        }
    }

    /* Ring */
    Item {
        id: ring
        visible: zone.shape === "ring"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(zone.width, Math.max(px(200), Math.min(px(340), zone.room))); height: width
        readonly property real reach: width * 0.42          /* from the middle to its lights */
        Rectangle { anchors.centerIn: parent; width: ring.reach * 2; height: width; radius: width / 2; color: theme.bg0; border.color: theme.line }
        Repeater {
            model: zone.shape === "ring" ? zone.count : 0
            Rectangle {
                readonly property int ledIndex: zone.start + index
                readonly property real a: 2 * Math.PI * index / zone.count - Math.PI / 2
                width: Math.max(px(8), Math.min(px(32), ring.reach * 4.4 / zone.count)); height: width; radius: width / 2
                x: ring.width / 2 + Math.cos(a) * ring.reach - width / 2
                y: ring.height / 2 + Math.sin(a) * ring.reach - height / 2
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
        readonly property int lines: zone.info && zone.info.map ? Math.max(1, Math.ceil(zone.info.map.length / cols)) : 1
        readonly property real cell: Math.max(8, Math.min(px(44), (zone.width - (cols - 1) * spacing) / cols, Math.max(px(26), zone.room / lines - spacing)))
        anchors.horizontalCenter: parent.horizontalCenter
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
        anchors.centerIn: parent; width: px(28); height: width; radius: width / 2
        color: zone.led(0)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        Halo { }
        Image { visible: zone.lit(0); anchors.fill: parent; source: "qrc:/images/ui/glint.png"; smooth: true }
    }

    MouseArea {
        anchors.fill: parent
        visible: zone.painting
        cursorShape: Qt.CrossCursor
        preventStealing: true
        property point from
        /* A quick mouse is seen only here and there: every light on the way counts */
        function sweep(x, y) {
            var steps = Math.max(1, Math.ceil(Math.hypot(x - from.x, y - from.y) / px(5))), lights = []
            for(var i = 1; i <= steps; i++) {
                var light = zone.ledAt(from.x + (x - from.x) * i / steps, from.y + (y - from.y) * i / steps)
                if(light >= 0 && light !== zone.lastPainted) { zone.lastPainted = light; lights.push(light) }
            }
            from = Qt.point(x, y)
            if(lights.length > 0) zone.paint(lights)
        }
        onPressed: (m) => { zone.lastPainted = -1; from = Qt.point(m.x, m.y); zone.stroke(); sweep(m.x, m.y) }
        onPositionChanged: (m) => sweep(m.x, m.y)
        onReleased: zone.lastPainted = -1
    }
}
