import QtQuick
import TrapShack 1.0

/* A connected part: how it looks now, its name and its state. tall puts the
   picture over the words. part: { picture, name, detail, made (what its
   maker calls it), and cooler (a key), device (an index) or open (a page) } */
Card {
    id: card
    property var part
    property bool tall: false
    readonly property var cooler: part && part.cooler ? screens.coolers.find(function(c) { return c.key === part.cooler }) || null : null
    readonly property var state: cooler ? root.coolerState(cooler) : { text: "Connected", shade: theme.good }
    look: SurfaceArt.Tile
    hovered: cm.containsMouse

    HardwarePicture {
        id: picture
        /* The hoses of a cooler run off the top of the card */
        readonly property bool hung: model === "cooler"
        x: card.tall ? 14 : 10; y: hung ? 1 : card.tall ? 12 : 6
        width: card.tall ? parent.width - 28 : Math.round(parent.width * (hung ? 0.64 : 0.60))
        height: hung && !card.tall ? Math.min(parent.height - 12, width / 1.5) : parent.height - y - (card.tall ? 88 : 6)
        /* The fans leave room round them for their light */
        scale: model === "fans" ? (card.tall ? 1.1 : 1.14) : 1
        model: card.part ? card.part.picture : ""
        screen: card.cooler
        tick: root.history.length
    }
    Column {
        x: card.tall ? 18 : Math.round(parent.width * 0.60) + 16
        width: parent.width - x - (card.tall ? 48 : 4)
        y: card.tall ? parent.height - height - 14 : (parent.height - height) / 2
        spacing: card.tall ? 2 : 4
        Text { width: parent.width; text: card.part ? card.part.name : ""; color: theme.text; font.family: theme.body; font.pixelSize: card.tall ? 15 : 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
        Text { width: parent.width; text: card.part ? card.part.detail : ""; color: theme.text2; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight }
        StatusDot { text: card.state.text; shade: card.state.shade }
    }
    Icon { anchors.right: parent.right; anchors.rightMargin: card.tall ? 14 : 8; anchors.bottom: parent.bottom; anchors.bottomMargin: card.tall ? 32 : 8; path: icons.right; size: card.tall ? 20 : 16; stroke: 1.8; color: cm.containsMouse ? theme.text : theme.muted }
    Clickable {
        id: cm
        name: card.part ? card.part.name : ""; round: theme.rTile; anchors.fill: parent
        onClicked: card.part.open ? root.go(card.part.open) : app.openDevice(card.part.device)
    }
    Tip { visible: cm.containsMouse && text !== ""; text: card.part && card.part.made ? card.part.made : ""; delay: 600 }
}
