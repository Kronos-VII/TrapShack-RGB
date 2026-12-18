import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* One effect as a small tile: its symbol and its name. The one playing has
   a 2 px accent edge; the description shows on hover */
Rectangle {
    id: tile
    property int effect
    property color tint
    property string title
    property string detail
    property bool active: false
    readonly property bool hovered: m.containsMouse
    signal clicked()

    width: 104; height: 96
    radius: theme.r
    color: m.containsMouse ? theme.hover : "transparent"
    border.width: active ? 2 : 1
    border.color: active ? theme.accent : (m.containsMouse ? theme.lineHi : theme.line)

    EffectLogo {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 14; width: 48; height: 48
        effect: tile.effect; color: tile.tint
        animate: root.inFront && (tile.active || m.containsMouse)
    }
    Text {
        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 6
        y: 68
        horizontalAlignment: Text.AlignHCenter
        text: tile.title
        color: tile.active || m.containsMouse ? theme.text : theme.text2
        font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
        elide: Text.ElideRight
    }
    Clickable { id: m; name: tile.title; round: theme.r; anchors.fill: parent; onClicked: tile.clicked() }
    Tip { visible: m.containsMouse && tile.detail !== ""; text: tile.detail; delay: 500 }
}
