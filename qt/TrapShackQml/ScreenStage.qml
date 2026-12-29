import QtQuick
import TrapShack 1.0

/* Lies over the picture of a screen: drag widgets into place, or by a handle
   to another size. A picture or GIF can be dropped on it too */
Item {
    id: stage
    objectName: "screenStage"
    property var desk
    property var ed                         /* the LayoutDraft */
    property bool still: false              /* the canvas is being moved: hands off the widgets */
    property bool quiet: false              /* the handles come with the mouse */
    property bool gridShown: false
    readonly property real off: Math.min(px(9), height * 0.045)
    property real guideX: -1
    property real guideY: -1

    activeFocusOnTab: true
    Accessible.role: Accessible.Pane
    Accessible.name: "Screen layout. Arrow keys move the chosen widget, Delete removes it"
    Keys.onPressed: (e) => {
        var step = e.modifiers & Qt.ShiftModifier ? 20 : 2, control = e.modifiers & Qt.ControlModifier
        if(e.key === Qt.Key_Left) ed.nudge(-step, 0)
        else if(e.key === Qt.Key_Right) ed.nudge(step, 0)
        else if(e.key === Qt.Key_Up) ed.nudge(0, -step)
        else if(e.key === Qt.Key_Down) ed.nudge(0, step)
        else if(e.key === Qt.Key_Delete) ed.remove()
        else if(control && (e.key === Qt.Key_Y || (e.key === Qt.Key_Z && e.modifiers & Qt.ShiftModifier))) ed.redo()
        else if(e.key === Qt.Key_Z && control) ed.undo()
        else if(e.key === Qt.Key_D && control) ed.copy()
        else return
        e.accepted = true
    }

    Item {
        anchors.fill: parent
        visible: stage.gridShown
        Repeater { model: 1000 / stage.ed.gridStep - 1; Rectangle { x: (index + 1) * stage.ed.gridStep / 1000 * stage.width; width: 1; height: stage.height; color: Qt.rgba(1, 1, 1, (index + 1) % 4 ? 0.07 : 0.16) } }
        Repeater { model: 1000 / stage.ed.gridStep - 1; Rectangle { y: (index + 1) * stage.ed.gridStep / 1000 * stage.height; height: 1; width: stage.width; color: Qt.rgba(1, 1, 1, (index + 1) % 4 ? 0.07 : 0.16) } }
    }

    MouseArea { anchors.fill: parent; enabled: !stage.still; onClicked: { stage.ed.chosen = -1; stage.forceActiveFocus() } }

    /* By count, so the one being dragged stays in hand as they move */
    Repeater {
        model: stage.still ? 0 : stage.ed.widgets.length
        Rectangle {
            id: piece
            readonly property var box: stage.ed.boxes[index] || ({ x: 0, y: 0, w: 0, h: 0 })
            readonly property bool on: stage.ed.chosen === index
            visible: !(stage.ed.widgets[index] || ({})).hidden || on
            x: box.x / 1000 * stage.width; y: box.y / 1000 * stage.height
            width: box.w / 1000 * stage.width; height: box.h / 1000 * stage.height
            color: "transparent"
            /* The box stands a little off what it is round */
            Rectangle {
                id: frame
                anchors.fill: parent; anchors.margins: -stage.off
                color: "transparent"
                border.width: Math.max(1, stage.width / 700)
                border.color: piece.on && !stage.quiet ? "#FFFFFF" : grab.containsMouse && !piece.on ? Qt.rgba(1, 1, 1, 0.35) : "transparent"
                Surface { visible: piece.on && stage.quiet; look: SurfaceArt.Dashed; radius: px(4) }
            }
            Repeater {
                model: piece.on ? 8 : 0
                Rectangle {
                    id: handle
                    readonly property int spot: index < 4 ? index : index + 1
                    readonly property int across: spot % 3 - 1
                    readonly property int down: Math.floor(spot / 3) - 1
                    readonly property real side: Math.max(px(5), Math.min(px(10), piece.height * 0.12))
                    x: frame.x + (spot % 3) / 2 * frame.width - side / 2; y: frame.y + Math.floor(spot / 3) / 2 * frame.height - side / 2
                    z: 1
                    opacity: stage.quiet && !grab.containsMouse && !pull.containsMouse && !pull.pressed ? 0 : 1
                    width: side; height: side; color: pull.containsMouse || pull.pressed ? theme.bright : "#FFFFFF"
                    MouseArea {
                        id: pull
                        anchors.fill: parent; anchors.margins: -Math.min(px(6), piece.height * 0.1)
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: handle.across === 0 ? Qt.SizeVerCursor : handle.down === 0 ? Qt.SizeHorCursor : handle.across === handle.down ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                        property var was: null
                        property var box: null
                        property point from
                        property bool moved: false
                        onPressed: (m) => { stage.forceActiveFocus(); was = stage.ed.one; box = piece.box; from = mapToItem(stage, m.x, m.y); moved = false }
                        onPositionChanged: (m) => {
                            if(!pressed || !was || !box) return
                            var at = mapToItem(stage, m.x, m.y), w = handle.across * box.w / 1000 * stage.width, h = handle.down * box.h / 1000 * stage.height
                            var times = 1 + ((at.x - from.x) * w + (at.y - from.y) * h) / Math.max(1, w * w + h * h)
                            if(!moved && Math.round(was.size * times) === was.size) return
                            if(!moved) { stage.ed.begin(); moved = true }
                            stage.ed.stretch(was, box, handle.across, handle.down, times)
                        }
                    }
                }
            }
            MouseArea {
                id: grab
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property real offX: 0
                property real offY: 0
                property bool moved: false
                function drop() { stage.guideX = -1; stage.guideY = -1 }
                onPressed: (m) => {
                    stage.forceActiveFocus()
                    stage.ed.chosen = index
                    var at = mapToItem(stage, m.x, m.y)
                    offX = stage.ed.one.x - at.x / stage.width * 1000
                    offY = stage.ed.one.y - at.y / stage.height * 1000
                    moved = false
                }
                onPositionChanged: (m) => {
                    var one = stage.ed.one
                    if(!pressed || !one) return
                    var p = mapToItem(stage, m.x, m.y), x = p.x / stage.width * 1000 + offX, y = p.y / stage.height * 1000 + offY, step = stage.ed.gridStep, to
                    if(stage.ed.grid) to = { x: Math.max(0, Math.min(1000, Math.round(x / step) * step)), y: Math.max(0, Math.min(1000, Math.round(y / step) * step)), guideX: -1, guideY: -1 }
                    else to = screens.snap(stage.ed.key, stage.ed.widgets, index, x, y)
                    stage.guideX = to.guideX; stage.guideY = to.guideY
                    if(to.x === one.x && to.y === one.y) return
                    if(!moved) { stage.ed.begin(); moved = true }
                    stage.ed.set({ x: to.x, y: to.y })
                }
                onReleased: drop()
                onCanceled: drop()
            }
        }
    }

    /* What it just lined up with */
    Rectangle { visible: stage.guideX >= 0; x: stage.guideX / 1000 * parent.width; width: 1; height: parent.height; color: theme.bright }
    Rectangle { visible: stage.guideY >= 0; y: stage.guideY / 1000 * parent.height; height: 1; width: parent.width; color: theme.bright }

    DropArea {
        id: drop
        anchors.fill: parent
        enabled: stage.desk.hasScreen
        keys: ["text/uri-list"]
        onDropped: (d) => { if(d.urls.length > 0) stage.desk.pickFile(d.urls[0].toString()) }
        Rectangle {
            visible: drop.containsDrag
            anchors.fill: parent; color: Qt.rgba(0, 0, 0, 0.6); border.color: theme.bright; border.width: 2
            Text { anchors.centerIn: parent; text: "Drop it here"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
        }
    }
}
