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
    property bool canStar: false
    property bool starred: false
    readonly property bool hovered: m.containsMouse || star.containsMouse
    signal clicked()
    signal starClicked()

    implicitWidth: 112; implicitHeight: 104
    Surface { look: tile.active ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: tile.hovered }
    EffectLogo {
        anchors.horizontalCenter: parent.horizontalCenter
        y: (parent.height - 28 - height) / 2 + 2
        width: Math.min(96, parent.height - 22); height: width
        effect: tile.effect; color: tile.tint
        animate: root.inFront && visible && (tile.active || tile.hovered)
    }
    Text {
        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 4
        anchors.bottom: parent.bottom; anchors.bottomMargin: 9
        horizontalAlignment: Text.AlignHCenter
        text: tile.title
        color: tile.active || tile.hovered ? theme.text : theme.soft
        font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold
        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
    }
    Clickable { id: m; name: tile.title; round: theme.r; anchors.fill: parent; onClicked: tile.clicked() }
    Tip { visible: m.containsMouse && tile.detail !== ""; text: tile.detail; delay: 500 }
    /* A favorite: its star stays, the others show theirs under the mouse */
    Clickable {
        id: star
        enabled: tile.canStar
        visible: tile.canStar
        opacity: tile.starred || tile.hovered || activeFocus ? 1 : 0
        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 2
        width: 28; height: 28; round: theme.rSmall
        name: (tile.starred ? "Remove from favorites: " : "Add to favorites: ") + tile.title
        onClicked: tile.starClicked()
        Icon { anchors.centerIn: parent; path: icons.star; size: 16; stroke: 1.6; color: tile.starred ? theme.accent : star.containsMouse ? theme.text : theme.text2; fill: tile.starred ? theme.accent : "transparent" }
        Tip { visible: star.containsMouse; text: tile.starred ? "Remove from favorites" : "Add to favorites"; delay: 400 }
    }
}
