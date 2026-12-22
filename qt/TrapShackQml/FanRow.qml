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

    implicitHeight: selected || !roomy ? px(77) : px(97)
    Surface { visible: row.selected; look: SurfaceArt.TileOn }
    Rectangle { visible: !row.selected && m.containsMouse; anchors.fill: parent; radius: theme.r; color: theme.hover }
    Rectangle { visible: !row.selected; anchors.bottom: parent.bottom; x: px(8); width: parent.width - px(15); height: 1; color: theme.line }
    Item {
        id: box
        x: px(10); width: row.implicitHeight > px(90) ? px(67) : px(56); height: width; anchors.verticalCenter: parent.verticalCenter
        Surface { look: SurfaceArt.Tile; radius: px(8) }
        FanRotor { visible: !row.pump; anchors.centerIn: parent; width: parent.width * 0.68; height: width; rpm: root.inFront && row.visible ? row.rpm : 0; color: row.selected ? theme.accent : theme.text }
        Icon { visible: row.pump; anchors.centerIn: parent; path: icons.cooler; size: px(31); stroke: 1.5; color: row.selected ? theme.accent : theme.text }
    }
    Column {
        anchors.left: box.right; anchors.leftMargin: px(15); anchors.right: arrow.left; anchors.rightMargin: px(5)
        anchors.verticalCenter: parent.verticalCenter
        spacing: 1
        Text { width: parent.width; text: row.title; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.DemiBold; elide: Text.ElideRight }
        Text { visible: text !== ""; width: parent.width; text: row.roomy || row.speed === "" ? row.detail : row.width < px(294) ? row.speed : row.speed + "  \u00b7  " + row.detail; color: theme.text2; font.family: theme.body; font.pixelSize: px(16); elide: Text.ElideRight; font.features: { "tnum": 1 } }
        Text { visible: row.roomy && text !== ""; width: parent.width; text: row.speed; color: theme.soft; font.family: theme.body; font.pixelSize: px(16); elide: Text.ElideRight; font.features: { "tnum": 1 } }
    }
    Icon { id: arrow; visible: !row.selected; anchors.right: parent.right; anchors.rightMargin: px(8); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(23); stroke: 1.8; color: m.containsMouse ? theme.text : theme.muted }
    Clickable { id: m; name: row.title; round: theme.r; anchors.fill: parent; onClicked: row.clicked() }
}
