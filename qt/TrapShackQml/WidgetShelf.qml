import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Widgets to put on a layout. The one lit is of the kind chosen on the canvas */
Card {
    id: shelf
    property var editor: null
    Layout.fillWidth: true
    implicitHeight: px(161)
    Heading { x: px(20); y: px(15); text: "Widgets" }
    RowLayout {
        anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(15); y: px(54); height: px(92)
        spacing: px(10)
        Repeater {
            model: shelf.editor ? shelf.editor.groups.length : 0
            Kind {
                readonly property var group: shelf.editor ? shelf.editor.groups[index] || null : null
                title: group ? group.name : ""; icon: group ? group.icon : ""
                on: group !== null && shelf.editor.group === group
                enabled: shelf.editor !== null && shelf.editor.widgets.length < 24
                tip: "Add it to the layout"
                onClicked: shelf.editor.add(group.kinds[0])
            }
        }
        Kind { title: "Image / GIF"; icon: icons.picture; tip: "Put a picture or GIF behind the widgets"; onClicked: shelf.editor.desk.pickFile(screens.browse(), true) }
    }

    component Kind: Item {
        id: kind
        property string title
        property string icon
        property string tip
        property bool on: false
        signal clicked()
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
        Surface { look: kind.on ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: wm.containsMouse }
        Icon { anchors.horizontalCenter: parent.horizontalCenter; y: px(15); path: kind.icon; size: px(31); stroke: 1.6; color: theme.text }
        Text {
            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: px(5); y: px(59)
            horizontalAlignment: Text.AlignHCenter
            text: kind.title; color: theme.text; font.family: theme.body; font.pixelSize: kind.width < px(86) ? px(13) : kind.width < px(104) ? px(14) : px(16); font.weight: Font.DemiBold
        }
        Clickable { id: wm; name: "Add " + kind.title; round: theme.r; anchors.fill: parent; onClicked: kind.clicked() }
        Tip { visible: wm.containsMouse; text: kind.tip; delay: 500 }
    }
}
