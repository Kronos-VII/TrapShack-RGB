import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The canvas: the screen in its true shape, with its tools round it */
Card {
    id: canvas
    property var desk
    property var ed
    property bool gridShown: false
    property real zoom: 1                   /* 1: all of it fits */
    property bool pan: false                /* the mouse moves the canvas, not the widgets */

    PanelHead {
        id: head
        text: canvas.width < px(560) ? "Canvas" : "Canvas Editor"; icon: icons.frame
        Group {
            Tool { icon: icons.undo; tip: "Undo  (Ctrl+Z)"; enabled: canvas.ed.past.length > 0 || canvas.desk.pick !== null; onClicked: canvas.ed.undo() }
            Tool { icon: icons.redo; tip: "Redo  (Ctrl+Y)"; enabled: canvas.ed.future.length > 0; onClicked: canvas.ed.redo() }
        }
        Group {
            Tool { icon: icons.minus; tip: "Smaller  (Ctrl + scroll)"; enabled: canvas.zoom > 1; onClicked: canvas.zoom = Math.max(1, canvas.zoom - 0.25) }
            Text { anchors.verticalCenter: parent.verticalCenter; width: px(56); horizontalAlignment: Text.AlignHCenter; text: Math.round(table.wide / canvas.desk.panelWidth * Screen.devicePixelRatio * 100) + " %"; color: theme.text; font.family: theme.body; font.pixelSize: px(17); font.features: { "tnum": 1 } }
            Tool { icon: icons.plus; tip: "Larger  (Ctrl + scroll)"; enabled: canvas.zoom < 4; onClicked: canvas.zoom = Math.min(4, canvas.zoom + 0.25) }
        }
        Group { Tool { icon: icons.fit; tip: "All of it"; onClicked: canvas.zoom = 1 } }
    }
    Text {
        id: size
        x: px(238); y: px(15); width: Math.max(0, head.width - x - px(330)); visible: width > px(110)
        text: canvas.desk.hasScreen ? canvas.desk.screenOnly && canvas.desk.panelWidth > canvas.desk.panelHeight * 3.9 ? "8.8\" Panel (" + canvas.desk.panelWidth + " × " + canvas.desk.panelHeight + ")" : canvas.desk.panelWidth + " × " + canvas.desk.panelHeight : ""
        color: theme.text; font.family: theme.body; font.pixelSize: px(17); elide: Text.ElideRight
    }

    Flickable {
        id: table
        readonly property real fit: Math.min((width - px(38)) / canvas.desk.panelWidth, (height - px(36)) / canvas.desk.panelHeight)
        readonly property real wide: Math.round(canvas.desk.panelWidth * fit * canvas.zoom)
        readonly property real high: Math.round(canvas.desk.panelHeight * fit * canvas.zoom)
        x: 1; y: head.height + px(4); width: parent.width - 2; height: parent.height - y - tools.height - px(18)
        clip: true
        contentWidth: Math.max(width, wide + px(38)); contentHeight: Math.max(height, high + px(36))
        boundsBehavior: Flickable.StopAtBounds
        interactive: canvas.pan
        WheelHandler { acceptedModifiers: Qt.ControlModifier; onWheel: (w) => { canvas.zoom = Math.max(1, Math.min(4, canvas.zoom + (w.angleDelta.y > 0 ? 0.25 : -0.25))) } }
        Repeater { model: Math.max(0, Math.ceil(table.contentWidth / px(18))); Rectangle { x: index * px(18); width: 1; height: table.contentHeight; color: "#FFFFFF"; opacity: 0.035 } }
        Repeater { model: Math.max(0, Math.ceil(table.contentHeight / px(18))); Rectangle { y: index * px(18); width: table.contentWidth; height: 1; color: "#FFFFFF"; opacity: 0.035 } }
        MouseArea { width: table.contentWidth; height: table.contentHeight; enabled: !canvas.pan; onClicked: canvas.ed.chosen = -1 }
        Rectangle {
            x: Math.round((table.contentWidth - width) / 2); y: Math.round((table.contentHeight - height) / 2)
            width: table.wide; height: table.high
            color: "#050506"
            Image { anchors.fill: parent; source: canvas.desk.source; cache: false; smooth: true; mipmap: true }
            Text { visible: canvas.desk.source === ""; anchors.centerIn: parent; text: canvas.desk.tab === "builtin" ? "The screen is off" : ""; color: theme.text2; font.family: theme.body; font.pixelSize: px(18) }
            ScreenStage { anchors.fill: parent; visible: canvas.desk.hasScreen; desk: canvas.desk; ed: canvas.ed; still: canvas.pan; gridShown: canvas.gridShown }
            Rectangle { anchors.fill: parent; anchors.margins: -1; color: "transparent"; border.color: theme.bright; opacity: 0.75 }
        }
    }
    PlaceForm {
        visible: canvas.desk.pick !== null
        desk: canvas.desk
        x: px(24); width: parent.width - px(48); anchors.bottom: parent.bottom; anchors.bottomMargin: px(12)
        onVisibleChanged: canvas.pan = false
    }
    Text {
        x: px(20); width: parent.width - px(40); y: canvas.desk.pick ? table.y + px(8) : table.y + table.height - height; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
        text: canvas.desk.news; color: theme.text2; font.family: theme.body; font.pixelSize: px(15)
    }

    Flow {
        id: tools
        visible: canvas.desk.pick === null
        readonly property real natural: px(771)
        x: Math.max(px(12), (parent.width - Math.min(natural, parent.width)) / 2); width: Math.min(natural, parent.width - px(24))
        anchors.bottom: parent.bottom; anchors.bottomMargin: px(12)
        spacing: px(14)
        Group {
            Tool { icon: icons.pointer; tip: "Choose and move widgets"; lit: !canvas.pan; onClicked: canvas.pan = false }
            Tool { icon: icons.moveAll; tip: "Move the canvas, once it is larger than its place"; lit: canvas.pan; onClicked: canvas.pan = true }
        }
        Group { Tool { icon: icons.fit; tip: "As large as fits"; enabled: tools.any; onClicked: canvas.ed.fill() } }
        Group { Tool { icon: icons.copy; tip: "Duplicate  (Ctrl+D)"; enabled: tools.any && !canvas.ed.full; onClicked: canvas.ed.copy() } }
        Group {
            Tool { icon: icons.alignLeft; tip: "To the left"; enabled: tools.any; onClicked: canvas.ed.align(0, -1) }
            Tool { icon: icons.alignCenter; tip: "To the middle, across"; enabled: tools.any; onClicked: canvas.ed.align(1, -1) }
            Tool { icon: icons.alignRight; tip: "To the right"; enabled: tools.any; onClicked: canvas.ed.align(2, -1) }
        }
        Group {
            Tool { icon: icons.alignTop; tip: "To the top"; enabled: tools.any; onClicked: canvas.ed.align(-1, 0) }
            Tool { icon: icons.alignMiddle; tip: "To the middle, up and down"; enabled: tools.any; onClicked: canvas.ed.align(-1, 1) }
            Tool { icon: icons.alignBottom; tip: "To the bottom"; enabled: tools.any; onClicked: canvas.ed.align(-1, 2) }
        }
        Group {
            Tool { icon: icons.toFront; tip: "One up"; enabled: tools.any && canvas.ed.chosen < canvas.ed.widgets.length - 1; onClicked: canvas.ed.moveTo(canvas.ed.chosen, canvas.ed.chosen + 1) }
            Tool { icon: icons.toBack; tip: "One down"; enabled: tools.any && canvas.ed.chosen > 0; onClicked: canvas.ed.moveTo(canvas.ed.chosen, canvas.ed.chosen - 1) }
        }
        Group { Tool { icon: icons.trash; tip: "Remove  (Delete)"; enabled: tools.any; onClicked: canvas.ed.remove() } }
        readonly property bool any: canvas.ed.one !== null
    }

    /* Tools that belong together share one button */
    component Group: Item {
        default property alias tools: slot.data
        implicitWidth: slot.implicitWidth; implicitHeight: px(41)
        width: implicitWidth; height: implicitHeight
        Surface { look: SurfaceArt.Button }
        Row { id: slot; height: parent.height }
    }
    component Tool: Item {
        id: tool
        property string icon
        property string tip
        property bool lit: false
        signal clicked()
        width: px(48); height: parent ? parent.height : 0
        Surface { visible: tool.lit; look: SurfaceArt.Bright }
        Icon { anchors.centerIn: parent; path: tool.icon; size: px(26); stroke: 1.6; color: tm.containsMouse || tool.lit ? "#FFFFFF" : theme.soft; opacity: tool.enabled ? 1 : 0.4 }
        Clickable { id: tm; name: tool.tip; round: theme.r; anchors.fill: parent; onClicked: tool.clicked() }
        Tip { visible: tm.containsMouse; text: tool.tip }
    }
}
