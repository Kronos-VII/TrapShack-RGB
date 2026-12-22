import QtQuick
import TrapShack 1.0

/* One effect as a tile: how it looks and its name, the one playing lit.
   The description shows on hover */
Item {
    id: tile
    property int effect
    property color tint
    property string title
    property string detail
    property bool active: false
    readonly property bool hovered: m.containsMouse
    signal clicked()

    implicitWidth: 112; implicitHeight: 104
    Surface { look: tile.active ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: m.containsMouse }
    EffectLogo {
        anchors.horizontalCenter: parent.horizontalCenter
        y: (parent.height - 28 - height) / 2 + 2
        width: Math.min(96, parent.height - 22); height: width
        effect: tile.effect; color: tile.tint
        animate: root.inFront && visible && (tile.active || m.containsMouse)
    }
    Text {
        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 4
        anchors.bottom: parent.bottom; anchors.bottomMargin: 9
        horizontalAlignment: Text.AlignHCenter
        text: tile.title
        color: tile.active || m.containsMouse ? theme.text : theme.soft
        font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold
        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
    }
    Clickable { id: m; name: tile.title; round: theme.r; anchors.fill: parent; onClicked: tile.clicked() }
    Tip { visible: m.containsMouse && tile.detail !== ""; text: tile.detail; delay: 500 }
}
