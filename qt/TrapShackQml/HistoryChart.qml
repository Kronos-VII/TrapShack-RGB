import QtQuick
import TrapShack 1.0

/* Readings over time. lines: [{ key, color, on }], keys of root.history */
ChartFrame {
    id: chart
    property var lines: []
    property int minutes: 30
    property string unit: " °C"
    property real ceiling: 0            /* 0: as high as the readings need */
    /* By the clock instead of how long ago */
    property bool clock: false
    readonly property real highEnd: {
        if(ceiling > 0) return ceiling
        var most = 0
        for(var i = 0; i < lines.length; i++) if(lines[i].on) most = Math.max(most, root.highestOf(lines[i].key, minutes))
        var step = most > 4000 ? 2000 : most > 1500 ? 1000 : 500
        return Math.max(step * 2, Math.ceil(most / step) * step)
    }
    readonly property int steps: ceiling > 0 ? 5 : Math.max(2, Math.min(6, Math.round(highEnd / (highEnd > 4000 ? 2000 : highEnd > 1500 ? 1000 : 500))))
    gutter: ceiling > 0 ? 58 : 82
    ys: { var out = []; for(var i = 0; i <= steps; i++) out.push({ at: i / steps, text: Math.round(highEnd * i / steps) + unit }); return out }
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
            points: visible ? root.series(chart.lines[index].key, chart.minutes, 0, chart.highEnd) : []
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
        x: at + 12 + width > parent.width ? at - 12 - width : at + 12; y: 8
        width: told.implicitWidth + 20; height: told.implicitHeight + 14; radius: theme.rSmall
        color: theme.bg2; border.color: theme.lineHi
        Column {
            id: told
            x: 10; y: 7
            spacing: 2
            Text { text: chart.picked ? Qt.formatTime(new Date(chart.picked.sample.t), "hh:mm:ss") : ""; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.features: { "tnum": 1 } }
            Repeater {
                model: chart.lines.length
                Row {
                    id: entry
                    readonly property var line: chart.lines[index]
                    readonly property real value: chart.picked ? chart.picked.sample[line.key] : -1
                    visible: line.on
                    spacing: 7
                    Rectangle { width: 8; height: 8; radius: 2; anchors.verticalCenter: parent.verticalCenter; color: entry.line.color }
                    Text { text: root.real(entry.line.key, entry.value) ? Math.round(entry.value) + chart.unit : "--"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                }
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.history.length < 2
        text: "Collecting readings…"
        color: theme.muted; font.family: theme.body; font.pixelSize: 13
    }
}
