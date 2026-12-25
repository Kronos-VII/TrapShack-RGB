import QtQuick
import TrapShack 1.0

/* A fan curve: speed against temperature. With editable on, any point can
   be dragged, a click on the line adds one and a right click takes one away;
   edited(points) says so. The dot is where it runs now */
ChartFrame {
    id: chart
    property var points: []                 /* [{ t, p }] */
    property bool editable: false
    property bool liquid: false             /* liquid sits far below the CPU, so it gets its own scale */
    property real fixed: -1                 /* a flat speed instead of a curve */
    property bool dashed: false
    property var ghost: []                  /* another curve to compare with, over this one */
    property int floor: 0                   /* it never runs slower, so no point goes below it */
    property bool showFloor: false
    property real temp: 0
    property color shade: theme.text        /* of the temperature now */
    property real percent: -1
    property bool dimmed: false
    property bool dragging: false           /* a point is held */
    property int over: -1                   /* the point the mouse is on */
    signal edited(var points)

    readonly property real tMin: 20
    readonly property real tMax: liquid ? 60 : 100
    readonly property int mostPoints: 10
    readonly property int apart: 2          /* degrees between two points, at least */
    readonly property bool shaping: editable && fixed < 0 && !dimmed && points.length > 1
    /* The speed the line has at a temperature */
    function speedAt(t) {
        var p = points
        if(t <= p[0].t) return p[0].p
        for(var i = 1; i < p.length; i++) if(t <= p[i].t) return p[i - 1].p + (p[i].p - p[i - 1].p) * (t - p[i - 1].t) / Math.max(0.01, p[i].t - p[i - 1].t)
        return p[p.length - 1].p
    }
    function roomAt(t) { return shaping && points.length < mostPoints && !points.some(function(p) { return Math.abs(p.t - t) < apart }) }
    /* A new point lies on the line, so nothing changes until it is moved */
    function add(t) {
        t = Math.round(t)
        if(!roomAt(t)) return
        edited(points.map(function(p) { return { t: p.t, p: p.p } }).concat([{ t: t, p: Math.round(speedAt(t)) }]).sort(function(a, b) { return a.t - b.t }))
    }
    function takeOut(index) {
        if(!shaping || points.length <= 2) return
        over = -1
        edited(points.filter(function(p, i) { return i !== index }))
    }
    function ax(t) { return Math.max(0, Math.min(1, (t - tMin) / (tMax - tMin))) }
    ys: [0, 20, 40, 60, 80, 100].map(function(p) { return { at: p / 100, text: p + " %" } })
    xs: (root.fahrenheit ? (liquid ? [70, 80, 90, 100, 110, 120, 130, 140] : [80, 100, 120, 140, 160, 180, 200]) : liquid ? [20, 30, 40, 50, 60] : [20, 30, 40, 50, 60, 70, 80, 90, 100])
        .map(function(t) { return { at: chart.ax(root.celsius(t)), text: t + " " + root.degree } })

    PlotLine {
        anchors.fill: parent
        opacity: chart.dimmed ? 0.3 : 1
        color: theme.bright
        lineWidth: px(4.5); fill: 0.92; dashed: chart.dashed
        points: {
            if(chart.fixed >= 0) return [0, chart.fixed / 100, 1, chart.fixed / 100]
            var p = chart.points, out = []
            if(!p || p.length === 0) return out
            out.push(0, p[0].p / 100)
            for(var i = 0; i < p.length; i++) out.push(chart.ax(p[i].t), p[i].p / 100)
            out.push(1, p[p.length - 1].p / 100)
            return out
        }
    }

    PlotLine {
        anchors.fill: parent
        visible: chart.ghost.length > 1
        color: theme.text; lineWidth: px(3); fill: 0; dashed: true
        points: visible ? [0, chart.ghost[0].p / 100].concat(chart.ghost.reduce(function(out, p) { return out.concat([chart.ax(p.t), p.p / 100]) }, []), [1, chart.ghost[chart.ghost.length - 1].p / 100]) : []
    }

    /* The safe minimum */
    Item {
        visible: chart.showFloor
        y: (1 - chart.floor / 100) * parent.height; width: parent.width; height: parent.height - y
        Rectangle { anchors.fill: parent; color: Qt.rgba(0, 0, 0, 0.32) }
        Row {
            y: -1; width: parent.width; height: 2; clip: true; spacing: px(6)
            Repeater { model: Math.ceil(parent.width / px(15)); Rectangle { width: px(9); height: 2; color: theme.soft } }
        }
        Text { anchors.right: parent.right; anchors.rightMargin: px(12); y: px(7); text: "Safe minimum " + chart.floor + " %"; color: theme.text; font.family: theme.body; font.pixelSize: px(15); font.weight: Font.Medium }
    }

    /* Now */
    Rectangle {
        visible: chart.temp > 0 && !chart.dimmed
        x: chart.ax(chart.temp) * parent.width; width: 1; height: parent.height; color: theme.lineHi
        Behavior on x { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }
    }
    Item {
        id: here
        z: 1
        visible: chart.temp > 0 && chart.percent >= 0 && !chart.dimmed
        x: chart.ax(chart.temp) * parent.width
        y: (1 - Math.min(100, chart.percent) / 100) * parent.height
        Behavior on x { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }
        Behavior on y { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }
        Rectangle { anchors.centerIn: parent; width: px(23); height: px(23); radius: px(12); color: theme.tint(0.28) }
        Rectangle { anchors.centerIn: parent; width: px(10); height: px(10); radius: px(5); color: theme.accent; border.color: theme.text; border.width: 1 }
        Bubble {
            visible: chart.editable && chart.over < 0 && !line.near
            /* Under the dot, clear of the curve, or over it near the foot */
            y: here.y < here.parent.height - px(56) ? px(20) : -height - px(18)
            x: Math.max(-here.x, Math.min(here.parent.width - here.x - width, -width / 2))
            lead: root.shown(chart.temp) + " " + root.degree
            text: "  ·  " + Math.round(chart.percent) + " %"
        }
    }

    /* On the line, where a click adds a point */
    MouseArea {
        id: line
        anchors.fill: parent
        enabled: chart.shaping; hoverEnabled: true
        readonly property real t: Math.round(chart.tMin + mouseX / Math.max(1, width) * (chart.tMax - chart.tMin))
        readonly property real level: chart.shaping ? (1 - chart.speedAt(t) / 100) * height : 0
        readonly property bool near: containsMouse && !chart.dragging && Math.abs(mouseY - level) < px(16) && chart.roomAt(t)
        cursorShape: near ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: if(near) chart.add(t)
        Item {
            visible: line.near
            x: chart.ax(line.t) * line.width; y: line.level
            Rectangle {
                anchors.centerIn: parent; width: px(21); height: width; radius: width / 2
                color: theme.bg2; border.color: "#FFFFFF"; border.width: Math.max(1, px(2))
                Icon { anchors.centerIn: parent; path: icons.plus; size: px(14); stroke: 3; color: "#FFFFFF" }
            }
            Bubble {
                y: line.level > px(56) ? -height - px(18) : px(20)
                x: Math.max(-parent.x, Math.min(line.width - parent.x - width, -width / 2))
                text: "Click to add a point"
            }
        }
    }

    /* Points */
    Repeater {
        model: chart.fixed >= 0 || chart.dimmed || !chart.points ? 0 : chart.points.length
        Item {
            id: handle
            readonly property var pt: chart.points[index] || { t: 20, p: 0 }
            x: chart.ax(pt.t) * parent.width; y: (1 - pt.p / 100) * parent.height
            Rectangle {
                anchors.centerIn: parent
                width: grab.containsMouse || grab.pressed ? px(23) : px(19); height: width; radius: width / 2
                color: "#FFFFFF"; border.color: theme.bright; border.width: px(5)
                Behavior on width { NumberAnimation { duration: theme.quick } }
            }
            MouseArea {
                id: grab
                x: -px(18); y: -px(18); width: px(36); height: px(36)
                enabled: chart.editable
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                preventStealing: true
                cursorShape: Qt.SizeAllCursor
                onPressedChanged: chart.dragging = pressed && pressedButtons === Qt.LeftButton
                onContainsMouseChanged: if(containsMouse) chart.over = index; else if(chart.over === index) chart.over = -1
                onClicked: (m) => { if(m.button === Qt.RightButton) chart.takeOut(index) }
                onPositionChanged: (m) => {
                    if(!chart.dragging) return
                    var plot = handle.parent, at = mapToItem(plot, m.x, m.y)
                    var pts = chart.points.map(function(p) { return { t: p.t, p: p.p } })
                    var lo = index > 0 ? pts[index - 1].t + chart.apart : chart.tMin
                    var hi = index < pts.length - 1 ? pts[index + 1].t - chart.apart : chart.tMax
                    pts[index] = { t: Math.round(Math.max(lo, Math.min(hi, chart.tMin + at.x / plot.width * (chart.tMax - chart.tMin)))),
                                   p: Math.round(Math.max(chart.floor, Math.min(100, (1 - at.y / plot.height) * 100))) }
                    chart.edited(pts)
                }
            }
            Bubble {
                visible: grab.containsMouse || grab.pressed
                z: 2
                y: handle.y > px(56) ? -height - px(18) : px(20)
                x: Math.max(-handle.x, Math.min(handle.parent.width - handle.x - width, -width / 2))
                text: root.shown(handle.pt.t) + " " + root.degree + "  ·  " + Math.round(handle.pt.p) + " %" + (chart.shaping && !grab.pressed && chart.points.length > 2 ? "  ·  Right-click to remove" : "")
            }
        }
    }

    component Bubble: Rectangle {
        property string text
        property string lead                /* before it, in the colour of the temperature */
        width: first.implicitWidth + words.implicitWidth + px(20); height: px(31); radius: px(8)
        color: theme.bg2; border.color: theme.lineHi
        Text { id: first; x: px(10); anchors.verticalCenter: parent.verticalCenter; text: parent.lead; color: chart.shade; font: words.font }
        Text { id: words; anchors.left: first.right; anchors.verticalCenter: parent.verticalCenter; text: parent.text; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
    }
}
