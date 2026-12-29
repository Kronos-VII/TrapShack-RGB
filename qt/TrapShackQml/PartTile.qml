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
        spacing: px(2)
        Icon { anchors.horizontalCenter: parent.horizontalCenter; path: tile.icon; size: Math.min(px(38), tile.height * 0.45); stroke: 1.6; color: theme.text }
        Text { anchors.horizontalCenter: parent.horizontalCenter; width: tile.width - px(14); horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: px(12); text: tile.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold; font.letterSpacing: -0.2 }
    }
    Clickable { id: wm; name: "Add " + tile.title; round: theme.rTile; anchors.fill: parent; onClicked: tile.clicked() }
    Tip { visible: tile.tip !== "" && wm.containsMouse; text: tile.tip; delay: 500 }
}
