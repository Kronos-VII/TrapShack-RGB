import QtQuick
import TrapShack 1.0

/* Takes a color from anywhere on the screen */
Item {
    id: dropper
    signal picked(color c)
    implicitWidth: px(40); implicitHeight: px(38)
    Surface { look: SurfaceArt.Button; hovered: press.containsMouse; pressed: press.pressed }
    Icon { anchors.centerIn: parent; path: icons.dropper; size: px(23); stroke: 1.6; color: theme.text }
    Clickable { id: press; name: "Pick a color from the screen"; round: theme.r; anchors.fill: parent; onClicked: app.pickFromScreen(String(dropper)) }
    Tip { visible: press.containsMouse; text: "Pick a color from the screen"; delay: 400 }
    Connections { target: app; function onScreenPicked(who, c) { if(who === String(dropper)) dropper.picked(c) } }
}
