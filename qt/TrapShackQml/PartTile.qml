import QtQuick
import TrapShack 1.0

/* Something to put on a screen: its sign with its name under it */
Item {
    id: tile
    property string title
    property string icon
    property string tip: ""
    property bool on: false
    signal clicked()
    opacity: enabled ? 1 : 0.4
    Surface { look: tile.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: wm.containsMouse; pressed: wm.pressed }
    Column {
        anchors.centerIn: parent
        spacing: px(4)
        Icon { anchors.horizontalCenter: parent.horizontalCenter; path: tile.icon; size: px(38); stroke: 1.45; color: theme.text }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: tile.title; color: theme.text; font.family: theme.body; font.pixelSize: px(16) }
    }
    Clickable { id: wm; name: "Add " + tile.title; round: theme.rTile; anchors.fill: parent; onClicked: tile.clicked() }
    Tip { visible: tile.tip !== "" && wm.containsMouse; text: tile.tip; delay: 500 }
}
