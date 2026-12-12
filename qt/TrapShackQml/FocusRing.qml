import QtQuick

/* The ring round a control reached with the keyboard (never shown for the mouse) */
Rectangle {
    property Item of: parent
    property real round: 12
    visible: of !== null && of.activeFocus
    anchors.fill: of; anchors.margins: -3
    radius: round + 3
    color: "transparent"
    border.width: 2; border.color: theme.tint(0.7)
    z: 10
}
