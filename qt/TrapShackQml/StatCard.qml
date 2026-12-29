import QtQuick
import TrapShack 1.0

/* One reading: its icon, name, value, a line under it, and how it has been the last few minutes */
Card {
    id: card
    property string icon
    property string label
    property string value: "--"
    property string unit
    property string detail
    property string corner              /* a second, smaller reading beside its name */
    property string series              /* a reading kept in root.history */
    property real least: unit === "RPM" ? 200 : 8              /* a change smaller than this stays small */
    property real celsius: -1           /* a temperature that gets warm says so by its colour */
    readonly property var warmth: root.warmth(series, celsius)
    readonly property color tone: warmth ? warmth.color : theme.text
    property string open: ""            /* the page a click leads to; none where it is empty */
    readonly property bool slim: width < px(300)        /* the line goes beside the detail, under the value */
    look: SurfaceArt.PanelLit
    hovered: way.containsMouse
    implicitHeight: px(109)

    Item {
        id: badge
        x: px(card.slim ? 18 : 20); anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: -px(7)
        width: px(63); height: px(61)
        Surface { look: SurfaceArt.Badge; radius: px(12) }
        Icon { anchors.centerIn: parent; path: card.icon; size: px(39); stroke: 1.5; color: theme.text }
    }
    Column {
        id: words
        x: px(card.slim ? 100 : 112); anchors.verticalCenter: parent.verticalCenter
        spacing: -px(2)
        Text { text: card.label; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium }
        Row {
            spacing: px(8)
            Text { id: number; text: card.value; color: card.tone; Behavior on color { ColorAnimation { duration: theme.move } } font.family: theme.display; font.pixelSize: theme.fontFigure; font.weight: Font.Bold; font.features: { "tnum": 1 } }
            Text { anchors.baseline: number.baseline; visible: card.value !== "--"; text: card.unit; color: number.color; font.family: theme.body; font.pixelSize: card.unit.length > 2 ? theme.fontLarge : theme.fontValue }
        }
        Text { id: small; text: card.detail !== "" ? (card.warmth && card.warmth.word === "Hot" ? "Hot  \u00b7  " : "") + card.detail : card.value === "--" ? "Not reported" : ""; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText }
    }
    Text { anchors.right: parent.right; anchors.rightMargin: px(18); y: words.y + px(3); text: card.corner; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall; font.features: { "tnum": 1 } }
    Spark {
        readonly property var range: root.rangeOf(card.series, 5, card.least)
        anchors.right: parent.right; anchors.rightMargin: px(11)
        anchors.bottom: parent.bottom; anchors.bottomMargin: px(card.slim ? 9 : 22)
        width: card.slim ? Math.min(px(68), card.width - words.x - small.implicitWidth - px(21)) : Math.max(0, Math.min(px(94), card.width - (card.unit.length > 2 ? px(268) : px(232)))); height: px(card.slim ? 28 : 40)
        visible: card.series !== "" && card.value !== "--" && width > px(40)
        series: card.series; lo: range[0]; hi: range[1]
        color: root.lineColor(card.series); lineWidth: px(3)
        fill: 0
    }
    Clickable { id: way; visible: card.open !== ""; name: card.label + ", " + card.value + (card.value === "--" ? "" : " " + card.unit) + (card.warmth ? ", " + card.warmth.word : ""); round: theme.rHero; anchors.fill: parent; onClicked: root.go(card.open) }
    HoverHandler { id: over }
    Tip {
        visible: card.warmth !== null && (way.containsMouse || over.hovered); delay: 700
        text: card.warmth ? card.warmth.word + ".  Warm from " + root.shown(card.warmth.warm) + " " + root.degree + ", hot from " + root.shown(card.warmth.hot) + " " + root.degree + "." : ""
    }
}
