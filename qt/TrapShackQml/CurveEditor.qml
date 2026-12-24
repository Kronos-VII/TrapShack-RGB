import QtQuick
import TrapShack 1.0

/* A fan curve: speed against temperature. With editable on, any point can
   be dragged; edited(points) says so. The dot is where it runs now */
ChartFrame {
    id: chart
    property var points: []                 /* [{ t, p }] */
    property bool editable: false
    property bool liquid: false             /* liquid sits far below the CPU, so it gets its own scale */
    property real fixed: -1                 /* a flat speed instead of a curve */
    property bool dashed: false
    property int floor: 0                   /* it never runs slower, so no point goes below it */
    property bool showFloor: false
    property real temp: 0
    property real percent: -1
    property bool dimmed: false
    property bool dragging: false           /* a point is held */
    signal edited(var points)

    readonly property real tMin: 20
    readonly property real tMax: liquid ? 60 : 100
    function ax(t) { return Math.max(0, Math.min(1, (t - tMin) / (tMax - tMin))) }
    ys: [0, 20, 40, 60, 80, 100].map(function(p) { return { at: p / 100, text: p + " %" } })
    xs: (liquid ? [20, 30, 40, 50, 60] : [20, 30, 40, 50, 60, 70, 80, 90, 100]).map(function(t) { return { at: chart.ax(t), text: t + " °C" } })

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
            visible: chart.editable
            /* Under the dot, clear of the curve, or over it near the foot */
            y: here.y < here.parent.height - px(56) ? px(20) : -height - px(18)
            x: Math.max(-here.x, Math.min(here.parent.width - here.x - width, -width / 2))
            text: Math.round(chart.temp) + " °C  ·  " + Math.round(chart.percent) + " %"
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
                preventStealing: true
                cursorShape: Qt.SizeAllCursor
                onPressedChanged: chart.dragging = pressed
                onPositionChanged: (m) => {
                    if(!pressed) return
                    var plot = handle.parent, at = mapToItem(plot, m.x, m.y)
                    var pts = chart.points.map(function(p) { return { t: p.t, p: p.p } })
                    var lo = index > 0 ? pts[index - 1].t + 2 : chart.tMin
                    var hi = index < pts.length - 1 ? pts[index + 1].t - 2 : chart.tMax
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
                text: Math.round(handle.pt.t) + " °C  ·  " + Math.round(handle.pt.p) + " %"
            }
        }
    }

    component Bubble: Rectangle {
        property string text
        width: words.implicitWidth + px(20); height: px(31); radius: px(8)
        color: theme.bg2; border.color: theme.lineHi
        Text { id: words; anchors.centerIn: parent; text: parent.text; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
    }
}
