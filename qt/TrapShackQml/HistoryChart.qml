import QtQuick
import TrapShack 1.0
import "Readings.js" as Readings

/* Readings over time. lines: [{ key, color, dashed, on }], keys of root.history.
   A drag across it asks for that stretch alone; whoever has the chart sets it */
ChartFrame {
    id: chart
    property var lines: []
    property int minutes: 30
    property var part: null             /* { minutes, end } of a stretch looked at closely; none: up to now */
    signal looked(var part)
    readonly property real wide: part ? part.minutes : minutes
    readonly property real end: part ? part.end : 0
    property string unit                /* none: temperatures, in °C or °F as chosen */
    readonly property bool heat: unit === ""
    readonly property string mark: heat ? " " + root.degree : unit
    function seen(v) { return heat ? root.degrees(v) : v }
    property real ceiling: 0            /* 0: as high as the readings need */
    property bool zoom: false           /* only the part of the scale the readings use */
    /* Whole steps round the readings, so the scale holds still while they wander */
    readonly property var span: {
        if(ceiling > 0) return heat && root.fahrenheit ? { low: 20, high: 220, steps: 5 } : { low: 0, high: ceiling, steps: 5 }
        var lo = Infinity, hi = 0
        for(var i = 0; i < lines.length; i++) {
            if(!lines[i].on) continue
            var ends = root.extremes(lines[i].key, wide, end)
            lo = Math.min(lo, seen(ends[0])); hi = Math.max(hi, seen(ends[1]))
        }
        return zoom ? around(lo, hi) : upTo(hi)
    }
    function upTo(most) {
        var step = most > 4000 ? 2000 : most > 1500 ? 1000 : 500, high = Math.max(step * 2, Math.ceil(most / step) * step)
        return { low: 0, high: high, steps: high / step }
    }
    function around(lo, hi) {
        var f = root.fahrenheit ? 2 : 1
        if(lo > hi) return f === 2 ? { low: 60, high: 180, steps: 3 } : { low: 20, high: 80, steps: 3 }
        var step = (hi - lo > 50 * f ? 20 : 10) * f, low = Math.max(0, Math.floor((lo - 2) / step) * step), high = Math.ceil((hi + 2) / step) * step
        /* A change of a degree or two stays small */
        while(high - low < 40 * f) { high += step; if(high - low < 40 * f && low > 0) low -= step }
        return { low: low, high: high, steps: (high - low) / step }
    }
    readonly property real low: span.low
    readonly property real high: span.high
    gutter: unit === " RPM" ? px(105) : px(74)
    ys: { var out = [], n = span.steps; for(var i = 0; i <= n; i++) out.push({ at: i / n, text: Math.round(low + (high - low) * i / n) + mark }); return out }
    function ago(m) { return m === 0 ? "Now" : "-" + (minutes >= 360 ? m / 60 + "h" : minutes % 6 === 0 ? m + "m" : m.toFixed(1) + "m") }
    xs: {
        var out = []
        if(part) { for(var n = 0; n <= 4; n++) { var t = end - wide * 60000 * (4 - n) / 4; out.push({ at: n / 4, text: wide < 8 ? root.clock(t) : root.hour(t) }) } return out }
        for(var i = 0; i <= 6; i++) { var m = minutes * (6 - i) / 6; out.push({ at: i / 6, text: ago(m) }) }
        return out
    }

    Repeater {
        model: chart.lines.length
        PlotLine {
            anchors.fill: parent
            visible: chart.lines[index].on
            color: chart.lines[index].color
            lineWidth: px(3)
            /* White lies over the colours under it, so it needs less */
            fill: chart.lines[index].dashed ? 0 : chart.lines[index].color.hsvSaturation < 0.25 ? 0.04 : 0.07
            dashed: chart.lines[index].dashed === true
            points: visible ? root.series(chart.lines[index].key, chart.wide, chart.heat ? root.celsius(chart.low) : chart.low, chart.heat ? root.celsius(chart.high) : chart.high, chart.end) : []
            /* Where it is now */
            Rectangle {
                readonly property real level: parent.points.length > 1 ? parent.points[parent.points.length - 1] : -1
                visible: chart.part === null && level >= 0
                x: parent.width - width / 2; y: (1 - level) * parent.height - height / 2
                width: px(9); height: width; radius: width / 2; color: parent.color
            }
        }
    }

    /* The reading nearest to a place on the chart, 0 to 1; none in a break or before the first */
    function nearest(at) {
        var h = root.history
        if(h.length < 2) return null
        var span = wide * 60000, last = end || h[h.length - 1].t, from = last - span, sample = Readings.nearest(h, from + Math.max(0, Math.min(1, at)) * span)
        return !sample || sample.t < from || sample.t > last ? null : { at: (sample.t - from) / span, sample: sample }
    }

    /* A drag picks a stretch */
    MouseArea {
        id: drag
        property real from: 0
        readonly property real to: Math.max(0, Math.min(width, mouseX))
        readonly property bool wideEnough: pressed && Math.abs(to - from) > px(8)
        anchors.fill: parent
        enabled: root.history.length > 1
        preventStealing: true
        onPressed: (mouse) => { root.leaveField(); from = mouse.x }
        onReleased: {
            if(Math.abs(to - from) <= px(8)) return
            var last = chart.end || root.history[root.history.length - 1].t, span = chart.wide * 60000
            chart.looked(Readings.part(root.history, last - span * (1 - Math.min(from, to) / width), last - span * (1 - Math.max(from, to) / width)))
        }
        onDoubleClicked: if(chart.part) chart.looked(null)
        Rectangle { visible: drag.wideEnough; x: Math.min(drag.from, drag.to); width: Math.abs(drag.to - drag.from); height: parent.height; color: Qt.rgba(1, 1, 1, 0.09); border.color: theme.thumb }
    }

    /* What it was where the mouse points */
    HoverHandler { id: over }
    readonly property var picked: over.hovered ? nearest(over.point.position.x / plot.width) : null
    Rectangle { visible: chart.picked !== null; x: chart.picked ? chart.picked.at * parent.width : 0; width: 1; height: parent.height; color: theme.thumb }
    Rectangle {
        visible: chart.picked !== null
        readonly property real at: chart.picked ? chart.picked.at * parent.width : 0
        x: at + px(15) + width > parent.width ? at - px(15) - width : at + px(15); y: px(10)
        width: told.implicitWidth + px(26); height: told.implicitHeight + px(18); radius: theme.rSmall
        color: theme.bg2; border.color: theme.lineHi
        Column {
            id: told
            x: px(13); y: px(9)
            spacing: 2
            Text { text: chart.picked ? (new Date(chart.picked.sample.t).getDate() !== new Date().getDate() ? "Yesterday, " : "") + root.clock(chart.picked.sample.t) : ""; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall; font.features: { "tnum": 1 } }
            Repeater {
                model: chart.lines.length
                Row {
                    id: entry
                    readonly property var line: chart.lines[index]
                    readonly property real value: chart.picked ? chart.picked.sample[line.key] : -1
                    visible: line.on
                    spacing: px(9)
                    LineKey { anchors.verticalCenter: parent.verticalCenter; line: entry.line }
                    Text { text: root.real(entry.line.key, entry.value) ? root.figure(entry.line.key, entry.value) + chart.mark : "--"; color: root.tone(entry.line.key, entry.value); font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                }
            }
            Text { visible: chart.part === null; text: "Drag to look closer"; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontTiny }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.history.length < 2
        text: app.fansProblem !== "" ? "No readings right now" : "Collecting readings…"
        color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText
    }
}
