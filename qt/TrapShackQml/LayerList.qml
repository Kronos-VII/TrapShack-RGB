import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* What is on a screen, the topmost first and the background last. Drag a
   row by its dots to change the order */
Card {
    id: layers
    property var desk
    property var ed
    readonly property int count: ed.widgets.length
    PanelHead { id: head; text: "Layers"; icon: icons.layers }

    ListView {
        id: list
        x: px(14); y: head.height + px(4); width: parent.width - px(28); height: parent.height - y - px(48)
        clip: true; spacing: px(3)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ThinBar { }
        model: layers.desk.tab === "face" ? layers.count + 1 : 0
        delegate: Item {
            id: row
            readonly property bool ground: index === layers.count
            readonly property int at: layers.count - 1 - index
            readonly property var widget: ground ? ({}) : layers.ed.widgets[at] || ({ kind: "text" })
            readonly property bool on: !ground && layers.ed.chosen === at
            readonly property bool seen: ground ? layers.ed.behind || layers.ed.back !== "black" : !widget.hidden
            width: list.width; height: px(38)
            z: grip.drag.active ? 2 : 0
            Card {
                id: face
                width: parent.width; height: parent.height
                look: row.on ? SurfaceArt.RowOn : SurfaceArt.Tile; hovered: rm.containsMouse
                Clickable { id: rm; name: title.text; round: theme.rTile; anchors.fill: parent; onClicked: layers.ed.chosen = row.ground ? -1 : row.at }
                Icon { visible: !row.ground; x: px(9); anchors.verticalCenter: parent.verticalCenter; path: icons.grip; size: px(22); stroke: 2.6; color: theme.soft }
                Icon {
                    x: px(44); anchors.verticalCenter: parent.verticalCenter; size: px(26); stroke: 1.5; color: theme.text
                    readonly property var group: row.ground ? null : layers.ed.groupOf(row.widget.kind)
                    path: row.ground ? icons.picture : group ? group.icon : icons.letters
                }
                Text {
                    id: title
                    x: px(85); width: parent.width - px(135); anchors.verticalCenter: parent.verticalCenter
                    text: row.ground ? layers.ed.behind ? "Your picture or GIF" : "Background" : layers.ed.nameOf(row.widget)
                    color: theme.text; opacity: row.seen ? 1 : 0.5; font.family: theme.body; font.pixelSize: theme.fontSmall; elide: Text.ElideRight
                }
                Tool {
                    readonly property bool picture: row.ground && layers.ed.behind
                    x: parent.width - px(46); icon: picture ? icons.trash : row.seen ? icons.eye : icons.eyeOff; name: (picture ? "Remove " : row.seen ? "Hide " : "Show ") + title.text
                    onClicked: if(picture) layers.ed.takeBehind(); else if(row.ground) layers.ed.setBack(row.seen ? "black" : "wave"); else layers.ed.toggleHidden(row.at)
                }
                MouseArea {
                    id: grip
                    enabled: !row.ground
                    width: px(38); height: parent.height
                    cursorShape: enabled ? Qt.SizeVerCursor : Qt.ArrowCursor
                    preventStealing: true
                    drag.target: face; drag.axis: Drag.YAxis
                    onPressed: root.leaveField()
                    onReleased: {
                        var by = Math.round(face.y / (row.height + list.spacing))
                        face.y = 0
                        layers.ed.moveTo(row.at, row.at - by)
                    }
                }
            }
        }
    }
    Text {
        visible: list.count === 0
        anchors.left: list.left; anchors.right: list.right; anchors.verticalCenter: list.verticalCenter; anchors.margins: px(8)
        horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
        text: layers.desk.tab === "builtin" ? "The screen shows its own display. Add something to make a layout." : "Your picture or GIF fills the screen. Pick a template to see your readings again."
        color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall
    }

    RowLayout {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: px(9); anchors.leftMargin: px(18); anchors.rightMargin: px(14)
        spacing: px(10)
        Foot { icon: icons.plus; tip: "Add text"; enabled: !layers.ed.full; onClicked: layers.ed.add("text") }
        Foot { icon: icons.copy; tip: "Duplicate"; enabled: layers.ed.one !== null && !layers.ed.full; onClicked: layers.ed.copy() }
        Foot { icon: icons.arrowUp; tip: "One up"; enabled: layers.ed.one !== null && layers.ed.chosen < layers.count - 1; onClicked: layers.ed.moveTo(layers.ed.chosen, layers.ed.chosen + 1) }
        Foot { icon: icons.arrowDown; tip: "One down"; enabled: layers.ed.one !== null && layers.ed.chosen > 0; onClicked: layers.ed.moveTo(layers.ed.chosen, layers.ed.chosen - 1) }
        Foot { icon: icons.trash; tip: "Remove"; enabled: layers.ed.one !== null; onClicked: layers.ed.remove() }
    }

    component Tool: Item {
        id: tool
        property string icon
        property string name
        signal clicked()
        width: px(40); height: parent.height
        Icon { anchors.centerIn: parent; path: tool.icon; size: px(24); stroke: 1.7; color: tm.containsMouse ? "#FFFFFF" : theme.soft }
        Clickable { id: tm; name: tool.name; round: theme.rSmall; anchors.fill: parent; onClicked: tool.clicked() }
    }
    component Foot: Btn { Layout.fillWidth: true; implicitHeight: px(34) }
}
