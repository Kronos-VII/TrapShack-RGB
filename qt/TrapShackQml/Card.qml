import QtQuick
import TrapShack 1.0

/* A panel of dark glass */
Item {
    id: card
    property int look: SurfaceArt.Panel
    property color edge: "transparent"      /* a line of its own round it */
    property bool hovered: false
    property real radius: look === SurfaceArt.Tile || look === SurfaceArt.TileOn || look === SurfaceArt.RowOn ? theme.rTile : theme.rHero
    Surface { look: card.look; radius: card.radius; edge: card.edge; hovered: card.hovered }
}
