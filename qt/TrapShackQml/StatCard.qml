import QtQuick
import TrapShack 1.0

/* One reading, lit by the accent from its left: its icon, name, value, a
   line under it, and how it has been the last few minutes */
Card {
    id: card
    property string icon
    property string label
    property string value: "--"
    property string unit
    property string detail
    property string series              /* a reading kept in root.history */
    property real least: unit === "RPM" ? 200 : 8              /* a change smaller than this stays small */
    property bool hot: false
    look: SurfaceArt.Stat
    implicitHeight: 110

    Icon { x: 20; y: 22; path: card.icon; size: 38; stroke: 1.15; color: card.hot ? theme.accent : theme.text }
    Column {
        x: 78; y: 12
        spacing: -1
        Text { text: card.label; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold }
        Row {
            spacing: 7
            Text { id: number; text: card.value; color: card.hot ? theme.accent : theme.text; font.family: theme.display; font.pixelSize: 28; font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: number.baseline; visible: card.value !== "--"; text: card.unit; color: theme.text; font.family: theme.body; font.pixelSize: card.unit.length > 2 ? 15 : 22 }
        }
        Text { text: card.detail; color: theme.soft; font.family: theme.body; font.pixelSize: 14 }
    }
    Spark {
        readonly property var range: root.rangeOf(card.series, 5, card.least)
        anchors.right: parent.right; anchors.rightMargin: 10
        anchors.bottom: parent.bottom; anchors.bottomMargin: 26
        width: Math.max(0, Math.min(84, card.width - 78 - 92)); height: 22
        visible: card.series !== "" && width > 30
        series: card.series; lo: range[0]; hi: range[1]
        fill: 0.16
    }
}
