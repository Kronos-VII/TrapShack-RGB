import QtQuick
import TrapShack 1.0

/* A fan or pump in the list, its blades turning as fast as the real ones */
Item {
    id: row
    property string title
    property string detail
    property string speed
    property real rpm: 0
    property bool pump: false
    property bool selected: false
    property bool roomy: true           /* three lines of words, when the list has the space */
    signal clicked()

    implicitHeight: selected || !roomy ? 70 : 88
    Surface { visible: row.selected; look: SurfaceArt.TileOn }
    Rectangle { visible: !row.selected && m.containsMouse; anchors.fill: parent; radius: theme.r; color: theme.hover }
    Rectangle { visible: !row.selected; anchors.bottom: parent.bottom; x: 6; width: parent.width - 12; height: 1; color: theme.line }
    Item {
        id: box
        x: 8; width: row.implicitHeight > 80 ? 62 : 52; height: width; anchors.verticalCenter: parent.verticalCenter
        Surface { look: SurfaceArt.Tile; radius: 6 }
        FanRotor { visible: !row.pump; anchors.centerIn: parent; width: parent.width * 0.68; height: width; rpm: root.inFront && row.visible ? row.rpm : 0; color: row.selected ? theme.accent : theme.text }
        Icon { visible: row.pump; anchors.centerIn: parent; path: icons.cooler; size: 30; stroke: 1.3; color: row.selected ? theme.accent : theme.text }
    }
    Column {
        anchors.left: box.right; anchors.leftMargin: 14; anchors.right: arrow.left; anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        spacing: 1
        Text { width: parent.width; text: row.title; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
        Text { visible: text !== ""; width: parent.width; text: row.roomy || row.speed === "" ? row.detail : row.width < 230 ? row.speed : row.speed + "  \u00b7  " + row.detail; color: theme.text2; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight; font.features: { "tnum": 1 } }
        Text { visible: row.roomy && text !== ""; width: parent.width; text: row.speed; color: theme.soft; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight; font.features: { "tnum": 1 } }
    }
    Icon { id: arrow; visible: !row.selected; anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: 24; stroke: 1.8; color: theme.text }
    Clickable { id: m; name: row.title; round: theme.r; anchors.fill: parent; onClicked: row.clicked() }
}
