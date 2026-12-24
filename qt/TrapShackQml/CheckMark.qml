import QtQuick

/* Ticked or not. What it belongs to takes the click */
Rectangle {
    property bool on: false
    implicitWidth: px(24); implicitHeight: px(24); radius: px(4)
    color: on ? theme.bright : "transparent"
    border.color: on ? theme.bright : "#77777C"; border.width: Math.max(1, px(1.6))
    Icon { visible: parent.on; anchors.centerIn: parent; path: icons.check; size: px(20); stroke: 2.4; color: "#FFFFFF" }
}
