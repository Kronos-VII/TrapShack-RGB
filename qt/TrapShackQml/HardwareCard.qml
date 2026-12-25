import QtQuick
import TrapShack 1.0

/* A connected part: how it looks now, its name and its state. tall puts the
   picture over the words. part: { picture, name, detail, made (what its
   maker calls it), and cooler (a key), device (an index), open (a page) or heat (the
   temperature that is its own) and light (it shows the main look) } */
Card {
    id: card
    property var part
    property bool tall: false
    property var preview: null          /* a ready-made look to see it in */
    readonly property var cooler: part && part.cooler ? screens.coolers.find(function(c) { return c.key === part.cooler }) || null : null
    readonly property var state: cooler ? root.coolerState(cooler) : { text: "Connected", shade: theme.good }
    readonly property real celsius: part && part.heat ? root.heat(part.heat) : -1       /* how warm it is, where that is read */
    look: SurfaceArt.Card
    hovered: cm.containsMouse

    HardwarePicture {
        id: picture
        /* The hoses of a cooler run off the top of the card */
        readonly property bool hung: model === "cooler"
        x: px(hung ? 26 : 16); y: hung ? 1 : px(14)
        width: card.tall ? parent.width - px(24) : Math.min(parent.width - px(178), px(272))
        height: (card.tall ? parent.height - px(104) : parent.height - px(hung ? 6 : 14)) - y
        model: card.part ? card.part.picture : ""
        screen: card.cooler
        tick: root.samples
        effect: card.preview ? card.preview.effect : app.effect; second: card.preview ? card.preview.second : app.second
        color: card.preview ? card.preview.color : app.color
        level: card.preview ? 100 : app.isOn ? Math.max(20, app.brightness) : 0
    }
    Column {
        x: card.tall ? px(22) : Math.min(parent.width - px(150), px(312))
        width: parent.width - x - (card.tall ? px(56) : px(8))
        y: card.tall ? parent.height - height - px(16) : (parent.height - height) / 2 - px(1)
        spacing: px(3)
        Text { id: called; width: parent.width; text: card.part ? card.part.name : ""; color: theme.text; font.family: theme.body; font.pixelSize: px(19); font.weight: Font.DemiBold; elide: Text.ElideRight }
        Row {
            width: parent.width
            spacing: px(8)
            EffectSwatch { visible: card.part !== null && card.part !== undefined && card.part.light === true; anchors.verticalCenter: parent.verticalCenter; width: px(16); height: width; inner: 0; effect: app.effect; color: app.color; second: app.second; brightness: Math.max(40, app.brightness); speed: app.speed; reverse: app.reverse; animate: false }
            Text { width: parent.width - (card.tall ? 0 : px(30)) - (x > 0 ? x : 0); text: card.part ? card.part.detail : ""; color: theme.text; font.family: theme.body; font.pixelSize: px(16); fontSizeMode: Text.HorizontalFit; minimumPixelSize: px(13); elide: Text.ElideRight }
        }
        Row {
            spacing: px(12)
            StatusDot { text: card.state.text; shade: card.state.shade }
            Text { visible: card.tall && card.celsius > 0; anchors.verticalCenter: parent.verticalCenter; text: root.shown(card.celsius) + " " + root.degree; color: card.celsius > 0 ? root.tone(card.part.heat, card.celsius) : theme.text; font.family: theme.body; font.pixelSize: px(16); font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
        }
    }
    Icon { anchors.right: parent.right; anchors.rightMargin: px(12); anchors.bottom: parent.bottom; anchors.bottomMargin: card.tall ? px(42) : (parent.height - height) / 2; path: icons.right; size: px(24); stroke: 2; color: cm.containsMouse ? "#FFFFFF" : theme.soft }
    Clickable {
        id: cm
        name: card.part ? card.part.name : ""; round: theme.rTile; anchors.fill: parent
        onClicked: card.part.cooler ? root.openScreen(card.part.open, card.part.cooler) : card.part.open ? root.go(card.part.open) : app.openDevice(card.part.device)
    }
    /* Which of two alike it is: its lights blink */
    HoverHandler { id: over }
    readonly property bool blinks: part !== null && part.device !== undefined && app.finding === part.device
    Btn {
        visible: card.tall && card.part !== null && card.part.findable === true && (over.hovered || card.blinks)
        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: px(12)
        implicitWidth: px(42); implicitHeight: px(40); iconSize: px(23)
        variant: card.blinks ? "primary" : "secondary"
        icon: icons.target; tip: card.blinks ? "Stop" : "Find it: its lights blink"
        onClicked: app.findDevice(card.part.device)
    }
    Tip { visible: cm.containsMouse && text !== ""; text: card.part && card.part.made ? card.part.made : called.truncated ? called.text : ""; delay: 600 }
}
