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
    implicitWidth: 150; implicitHeight: 134

    Item {
        id: glass
        width: parent.width; height: parent.height - (thumb.on ? 0 : 26)
        Surface { look: thumb.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: tm.containsMouse }
        Rectangle {
            x: thumb.on ? 9 : 5; y: x; width: parent.width - 2 * x; height: thumb.height - 26 - 2 * x
            radius: 5; color: "#050506"
            Image { anchors.centerIn: parent; readonly property real k: Math.min(parent.width / thumb.desk.panelWidth, parent.height / thumb.desk.panelHeight); width: thumb.desk.panelWidth * k; height: thumb.desk.panelHeight * k; cache: false; smooth: true; mipmap: true; source: thumb.source }
            Icon { visible: thumb.source === ""; anchors.centerIn: parent; path: thumb.icon; size: 32; stroke: 1.3; color: theme.text }
        }
    }
    Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: thumb.on ? 7 : 0; text: thumb.title; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
    Clickable { id: tm; name: thumb.title; round: theme.r; anchors.fill: parent; onClicked: thumb.clicked() }
}
