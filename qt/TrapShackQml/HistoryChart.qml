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
            fill: index === 0 ? 0.35 : 0
            points: visible ? root.series(chart.lines[index].key, chart.minutes, 0, chart.highEnd) : []
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.history.length < 2
        text: "Collecting readings…"
        color: theme.muted; font.family: theme.body; font.pixelSize: 14
    }
}
