import QtQuick

/* A Home tile: lifts a little on hover and eases in on arrival,
   one after another by `order` */
Card {
    id: tile
    property int order: 0
    property bool interactive: false
    signal clicked()

    readonly property bool hovered: hover.hovered
    border.color: hovered ? theme.lineHi : theme.line
    color: hovered ? theme.cardHi : theme.card
    Behavior on color { ColorAnimation { duration: 160 } }

    transform: [
        Translate { y: rise.y },
        Translate { y: tile.hovered && tile.interactive ? -2 : 0; Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } } }
    ]

    HoverHandler { id: hover }
    TapHandler { enabled: tile.interactive; onTapped: tile.clicked() }

    opacity: 0
    SequentialAnimation {
        running: true
        PauseAnimation { duration: 40 + tile.order * 55 }
        ParallelAnimation {
            NumberAnimation { target: tile; property: "opacity"; from: 0; to: 1; duration: 280; easing.type: Easing.OutCubic }
            NumberAnimation { target: rise; property: "y"; from: 12; to: 0; duration: 340; easing.type: Easing.OutCubic }
        }
    }
    Item { id: rise; visible: false; y: 12 }
}
