import QtQuick

/* The ring round a control reached with the keyboard (never shown for the mouse) */
Rectangle {
    property Item of: parent
    property real round: px(15)
    visible: of !== null && of.activeFocus
    anchors.fill: of; anchors.margins: -px(4)
    radius: round + px(4)
    color: "transparent"
    border.width: 2; border.color: theme.text       /* seen on every accent */
    z: 10
}
