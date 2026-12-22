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
    implicitHeight: 104

    Icon { x: 18; y: 20; path: card.icon; size: 28; stroke: 1.5; color: card.hot ? theme.accent : theme.text }
    Column {
        x: 62; anchors.verticalCenter: parent.verticalCenter
        spacing: 0
        Text { text: card.label; color: theme.soft; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
        Row {
            spacing: 5
            Text { id: number; text: card.value; color: card.hot ? theme.accent : theme.text; font.family: theme.display; font.pixelSize: 28; font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: number.baseline; visible: card.value !== "--"; text: card.unit; color: theme.text2; font.family: theme.body; font.pixelSize: card.unit.length > 2 ? 13 : 17 }
        }
        Text { text: card.detail; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
    }
    Spark {
        readonly property var range: root.rangeOf(card.series, 5, card.least)
        anchors.right: parent.right; anchors.rightMargin: 14
        anchors.bottom: parent.bottom; anchors.bottomMargin: 18
        width: Math.max(0, Math.min(84, card.width - 62 - 100)); height: 24
        visible: card.series !== "" && width > 30
        series: card.series; lo: range[0]; hi: range[1]
        fill: 0.10
    }
}
