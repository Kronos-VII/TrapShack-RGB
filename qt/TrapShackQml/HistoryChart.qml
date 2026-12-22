import QtQuick
import TrapShack 1.0

/* Readings over time. lines: [{ key, color, dashed, on }], keys of root.history */
ChartFrame {
    id: chart
    property var lines: []
    property int minutes: 30
    property string unit: " °C"
    property real ceiling: 0            /* 0: as high as the readings need */
    property bool zoom: false           /* only the part of the scale the readings use */
    /* By the clock instead of how long ago */
    property bool clock: false
    /* Whole steps round the readings, so the scale holds still while they wander */
    readonly property var span: {
        if(ceiling > 0) return { low: 0, high: ceiling, steps: 5 }
        var lo = Infinity, hi = 0
        for(var i = 0; i < lines.length; i++) {
            if(!lines[i].on) continue
            var ends = root.extremes(lines[i].key, minutes)
            lo = Math.min(lo, ends[0]); hi = Math.max(hi, ends[1])
        }
        return zoom ? around(lo, hi) : upTo(hi)
    }
    function upTo(most) {
        var step = most > 4000 ? 2000 : most > 1500 ? 1000 : 500, high = Math.max(step * 2, Math.ceil(most / step) * step)
        return { low: 0, high: high, steps: high / step }
    }
    function around(lo, hi) {
        if(lo > hi) return { low: 20, high: 80, steps: 3 }
        var step = hi - lo > 50 ? 20 : 10, low = Math.max(0, Math.floor((lo - 2) / step) * step), high = Math.ceil((hi + 2) / step) * step
        /* A change of a degree or two stays small */
        while(high - low < 40) { high += step; if(high - low < 40 && low > 0) low -= step }
        return { low: low, high: high, steps: (high - low) / step }
    }
    readonly property real low: span.low
    readonly property real high: span.high
    gutter: unit === " RPM" ? px(105) : px(74)
    ys: { var out = [], n = span.steps; for(var i = 0; i <= n; i++) out.push({ at: i / n, text: Math.round(low + (high - low) * i / n) + unit }); return out }
    function ago(m) { return m === 0 ? "Now" : "-" + (minutes % 6 === 0 ? m + "m" : m.toFixed(1) + "m") }
    readonly property var last: root.history.length > 0 ? root.history[root.history.length - 1].t : Date.now()
    xs: { var out = []; for(var i = 0; i <= 6; i++) { var m = minutes * (6 - i) / 6; out.push({ at: i / 6, text: clock ? Qt.formatTime(new Date(last - m * 60000), "hh:mm") : ago(m) }) } return out }

    Repeater {
        model: chart.lines.length
        PlotLine {
            anchors.fill: parent
            visible: chart.lines[index].on
            color: chart.lines[index].color
            lineWidth: 2
            fill: index === 0 ? 0.16 : 0
            dashed: chart.lines[index].dashed === true
            points: visible ? root.series(chart.lines[index].key, chart.minutes, chart.low, chart.high) : []
        }
    }

    /* The reading nearest to a place on the chart, 0 to 1; none in a break or before the first */
    function nearest(at) {
        var h = root.history
        if(h.length < 2) return null
        var wide = minutes * 60000, from = h[h.length - 1].t - wide, t = from + Math.max(0, Math.min(1, at)) * wide
        var lo = 0, hi = h.length - 1
        while(lo < hi) { var mid = (lo + hi) >> 1; if(h[mid].t < t) lo = mid + 1; else hi = mid }
        if(lo > 0 && t - h[lo - 1].t < h[lo].t - t) lo--
        return Math.abs(h[lo].t - t) > 45000 || h[lo].t < from ? null : { at: (h[lo].t - from) / wide, sample: h[lo] }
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
            Text { text: chart.picked ? Qt.formatTime(new Date(chart.picked.sample.t), "hh:mm:ss") : ""; color: theme.text2; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
            Repeater {
                model: chart.lines.length
                Row {
                    id: entry
                    readonly property var line: chart.lines[index]
                    readonly property real value: chart.picked ? chart.picked.sample[line.key] : -1
                    visible: line.on
                    spacing: px(9)
                    LineKey { anchors.verticalCenter: parent.verticalCenter; line: entry.line }
                    Text { text: root.real(entry.line.key, entry.value) ? Math.round(entry.value) + chart.unit : "--"; color: theme.text; font.family: theme.body; font.pixelSize: px(16); font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                }
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.history.length < 2
        text: "Collecting readings…"
        color: theme.muted; font.family: theme.body; font.pixelSize: px(17)
    }
}
