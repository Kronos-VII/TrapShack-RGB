import QtQuick
import TrapShack 1.0

/* The last five minutes of one reading, small */
PlotLine {
    property string series
    property real lo: 0
    property real hi: 100
    points: root.series(series, 5, lo, hi)
    color: theme.accent
    lineWidth: 2.2
    fill: 0.30
}
