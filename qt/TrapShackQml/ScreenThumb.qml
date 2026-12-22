import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* A layout as a picture of the screen with it on, its name under it. The
   chosen one is lit, name and all */
Item {
    id: thumb
    property var desk
    property string title
    property string source
    property string icon: desk && desk.screenOnly ? icons.power : icons.cooler     /* when there is no picture of it */
    property bool on: false
    signal clicked()
    implicitWidth: px(192); implicitHeight: px(172)

    Item {
        id: glass
        width: parent.width; height: parent.height - (thumb.on ? 0 : px(36))
        Surface { look: thumb.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: tm.containsMouse }
        Rectangle {
            x: thumb.on ? px(12) : px(6); y: x; width: parent.width - 2 * x; height: thumb.height - px(36) - 2 * x
            radius: px(6); color: "#050506"
            Image { anchors.centerIn: parent; readonly property real k: Math.min(parent.width / thumb.desk.panelWidth, parent.height / thumb.desk.panelHeight); width: thumb.desk.panelWidth * k; height: thumb.desk.panelHeight * k; cache: false; smooth: true; mipmap: true; source: thumb.source }
            Icon { visible: thumb.source === ""; anchors.centerIn: parent; path: thumb.icon; size: px(41); stroke: 1.3; color: theme.text }
        }
    }
    Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: px(6); text: thumb.title; color: theme.text; font.family: theme.body; font.pixelSize: px(17); font.weight: Font.DemiBold }
    Clickable { id: tm; name: thumb.title; round: theme.r; anchors.fill: parent; onClicked: thumb.clicked() }
}
