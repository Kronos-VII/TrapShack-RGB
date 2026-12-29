import QtQuick
import TrapShack 1.0

/* A fan or pump in the list, its blades turning as fast as the real ones.
   ticked: a change goes to it */
Item {
    id: row
    property string title
    property string detail
    property string speed
    property real rpm: 0
    property real part: -1          /* how hard it is driven, 0 to 1; -1: nothing says */
    property bool pump: false
    property bool selected: false
    property bool ticked: false
    readonly property bool slim: width < px(300)
    signal clicked()

    implicitHeight: px(49)
    Surface { look: row.selected ? SurfaceArt.RowOn : SurfaceArt.Tile; hovered: m.containsMouse }
    CheckMark { x: px(11); anchors.verticalCenter: parent.verticalCenter; width: px(19); height: px(19); on: row.ticked }
    Item {
        id: sign
        visible: !row.slim                      /* the name needs the room more */
        x: px(row.slim ? 37 : 46); width: px(32); height: width; anchors.verticalCenter: parent.verticalCenter
        FanRotor { visible: !row.pump; anchors.fill: parent; rpm: root.inFront && row.visible ? row.rpm : 0; color: theme.text }
        Icon { visible: row.pump; anchors.centerIn: parent; path: icons.cooler; size: px(30); stroke: 1.5; color: theme.text }
    }
    Column {
        anchors.left: row.slim ? sign.left : sign.right; anchors.leftMargin: px(row.slim ? 2 : 16); anchors.right: arrow.left; anchors.rightMargin: px(6)
        anchors.verticalCenter: parent.verticalCenter
        Item {
            width: parent.width; height: name.implicitHeight
            Text { id: name; width: parent.width - fast.implicitWidth - px(6); text: row.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Text { id: fast; anchors.right: parent.right; anchors.baseline: name.baseline; text: row.speed; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.features: { "tnum": 1 } }
        }
        Item {
            width: parent.width; height: under.implicitHeight
            Text { id: under; width: parent.width - (bar.visible ? bar.width + px(8) : 0); text: row.detail; color: theme.soft; font.family: theme.body; font.pixelSize: theme.fontTiny; elide: Text.ElideRight }
            Track { id: bar; visible: row.part >= 0; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; width: px(row.slim ? 50 : 74); height: px(5); part: row.part }
        }
    }
    Icon { id: arrow; anchors.right: parent.right; anchors.rightMargin: px(6); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(21); stroke: 1.8; color: theme.text }
    Clickable { id: m; name: row.title; round: theme.rTile; anchors.fill: parent; onClicked: row.clicked() }
    Tip { visible: m.containsMouse && name.truncated; text: row.title; delay: 600 }
}
