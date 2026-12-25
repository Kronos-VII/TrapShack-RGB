import QtQuick
import QtQuick.Controls.Basic
import TrapShack 1.0

/* A color as a button: it opens a wheel, the usual colors and the code.
   usual: there is a color of its own to go back to */
Item {
    id: button
    property color value
    property string name: "Color"
    property bool usual: false
    property string usualTip: "The usual color"
    signal picked(color c)
    signal cleared()
    implicitWidth: px(38); implicitHeight: px(38)
    opacity: enabled ? 1 : 0.4
    Surface { look: SurfaceArt.Button; hovered: cm.containsMouse; pressed: cm.pressed }
    Rectangle { anchors.fill: parent; anchors.margins: px(5); radius: px(4); color: button.value; border.color: Qt.rgba(1, 1, 1, 0.22) }
    Clickable { id: cm; name: button.name; round: theme.r; anchors.fill: parent; onClicked: pop.opened ? pop.close() : pop.open() }
    Tip { visible: cm.containsMouse && !pop.opened; text: button.name }
    Popup {
        id: pop
        x: button.width - width; y: button.mapToItem(root, 0, 0).y + button.height + height + px(16) < root.height ? button.height + px(8) : -height - px(8)
        padding: px(16)
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle { radius: theme.r; color: theme.bg2; border.color: theme.lineHi }
        contentItem: Column {
            spacing: px(12)
            ColorPickerBox { anchors.horizontalCenter: parent.horizontalCenter; width: px(190); height: width; value: button.value; onPicked: (c) => button.picked(c) }
            Grid { columns: 6; spacing: px(4); Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; current: Qt.colorEqual(swatch, button.value); onPicked: (c) => button.picked(c) } } }
            Row {
                spacing: px(10)
                Dropper { height: hex.height; onPicked: (c) => button.picked(c) }
                HexField { id: hex; width: px(button.usual ? 100 : 192); leftPadding: px(9); rightPadding: px(6); value: button.value; onPicked: (c) => button.picked(c) }
                Btn { visible: button.usual; width: px(82); text: "Auto"; tip: button.usualTip; onClicked: button.cleared() }
            }
        }
    }
}
