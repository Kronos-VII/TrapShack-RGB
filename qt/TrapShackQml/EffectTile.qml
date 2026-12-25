import QtQuick
import TrapShack 1.0

/* One effect as a tile: how it looks and its name, the one playing lit.
   The description shows on hover */
Item {
    id: tile
    property int effect
    property color swatch: "transparent"    /* a colour that comes with it; an effect with its own shows those */
    property color second: "transparent"    /* the other one of a look with two */
    property bool plainSwatch: false        /* only that colour, not the effect in it */
    property string title
    property string detail
    property bool active: false
    property bool canStar: false
    property bool starred: false
    readonly property bool hovered: m.containsMouse || star.containsMouse
    signal clicked()
    signal starClicked()

    implicitWidth: px(92); implicitHeight: px(86)
    Surface { look: tile.active ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: tile.hovered }
    EffectLogo {
        anchors.horizontalCenter: parent.horizontalCenter
        y: (parent.height - px(29) - height) / 2 + px(3)
        width: Math.min(px(60), parent.height - px(22)); height: width
        effect: tile.effect; color: theme.text; plain: true
        animate: root.inFront && visible && (tile.active || tile.hovered)
    }
    Text {
        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(4)
        anchors.bottom: parent.bottom; anchors.bottomMargin: px(9)
        horizontalAlignment: Text.AlignHCenter
        text: tile.title
        color: theme.text
        font.family: theme.body; font.pixelSize: px(15.5); font.weight: Font.DemiBold; font.letterSpacing: -0.2
        fontSizeMode: Text.HorizontalFit; minimumPixelSize: px(12)
    }
    EffectSwatch { visible: tile.swatch.a > 0 && tile.second.a === 0; x: px(8); y: px(8); width: px(16); height: width; effect: tile.plainSwatch ? 0 : tile.effect; color: tile.swatch; brightness: 100; inner: 0; animate: false }
    /* A look with two colors: half of each */
    Rectangle {
        visible: tile.second.a > 0
        x: px(8); y: px(8); width: px(16); height: width; radius: width / 2; rotation: 45
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.47; color: tile.swatch }
            GradientStop { position: 0.53; color: tile.second }
        }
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
        width: px(28); height: px(28); round: theme.rSmall
        name: (tile.starred ? "Remove from favorites: " : "Add to favorites: ") + tile.title
        onClicked: tile.starClicked()
        Icon { anchors.centerIn: parent; path: icons.star; size: px(16); stroke: 1.6; color: tile.starred ? theme.accent : star.containsMouse ? theme.text : theme.text2; fill: tile.starred ? theme.accent : "transparent" }
        Tip { visible: star.containsMouse; text: tile.starred ? "Remove from favorites" : "Add to favorites"; delay: 400 }
    }
}
