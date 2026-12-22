import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* A screen's own layout: drag the widgets on the canvas, they snap into line.
   Every change can be undone. LayoutPanel changes the chosen widget and
   WidgetShelf adds new ones */
RowLayout {
    id: editor
    objectName: "layoutEditor"
    property var desk                       /* the ScreenDesk it works for */
    property string key                     /* the screen it was opened on */
    readonly property var cooler: desk.cooler || ({})

    property var widgets: []
    property string back: "glow"
    property int chosen: -1
    property var past: []                   /* undo */
    property real guideX: -1
    property real guideY: -1
    readonly property var one: chosen >= 0 && chosen < widgets.length ? widgets[chosen] : null
    readonly property var boxes: screens.widgetBoxes(key, widgets)

    spacing: px(13)
    property real zoom: 1                   /* 1: the whole screen fits */

    /* Liquid, pump and cooler fan only where something reads them */
    readonly property var kinds: screens.widgetKinds.filter(function(k) { return screens.cooling || ["coolant", "pump", "fan"].indexOf(k.kind) < 0 })
    readonly property var backs: screens.backgrounds

    function kindOf(name) { return screens.widgetKinds.find(function(k) { return k.kind === name }) || ({ title: "", ring: false }) }

    onKeyChanged: open()
    function open() {
        chosen = -1; past = []
        var was = screens.layout(key)
        if(was.widgets && was.widgets.length > 0) { widgets = was.widgets; back = was.back || "glow" }
        else { start(screens.templates(key)[0]); send() }
    }
    Component.onDestruction: screens.keepLayout(key)

    /* Into the preview; the screen gets it with "Show on screen" */
    function send() { screens.drawLayout(key, { widgets: widgets, back: back }) }
    function start(template) { chosen = -1; widgets = template.widgets; back = template.back }

    function remember() { past = past.concat([{ widgets: widgets, back: back }]).slice(-50) }
    function undo() {
        if(past.length === 0) return
        widgets = past[past.length - 1].widgets
        back = past[past.length - 1].back
        past = past.slice(0, -1)
        if(chosen >= widgets.length) chosen = -1
        send()
    }
    function put(widget) { widgets = widgets.map(function(w, i) { return i === chosen ? widget : w }); send() }
    function set(changes) { if(one) put(Object.assign({}, one, changes)) }
    function change(changes) { if(one) { remember(); set(changes) } }
    /* Its text: a label, or the words themselves. Empty: the usual label */
    function write(words) {
        var widget = Object.assign({}, one)
        if(words === "") delete widget.text; else widget.text = words
        put(widget)
    }
    function paint(colour) {
        if(!one) return
        remember()
        var widget = Object.assign({}, one)
        if(colour === "") delete widget.colour; else widget.colour = colour
        put(widget)
    }
    function add(kind) {
        if(widgets.length >= 24) return
        remember()
        widgets = widgets.concat([{ kind: kind, style: "number", x: px(640), y: px(640), size: kind === "date" ? px(15) : kind === "logo" ? px(64) : kindOf(kind).ring ? px(51) : px(31) }])
        chosen = widgets.length - 1
        send()
    }
    function copy() {
        if(!one || widgets.length >= 24) return
        remember()
        widgets = widgets.concat([Object.assign({}, one, { x: Math.min(px(1280), one.x + px(38)), y: Math.min(px(1280), one.y + px(77)) })])
        chosen = widgets.length - 1
        send()
    }
    function remove() {
        if(!one) return
        remember()
        var gone = chosen
        chosen = -1
        widgets = widgets.filter(function(w, i) { return i !== gone })
        send()
    }
    function nudge(dx, dy) {
        if(one) change({ x: Math.max(0, Math.min(px(1280), one.x + dx)), y: Math.max(0, Math.min(px(1280), one.y + dy)) })
    }

    /* The kinds in groups, and the readings in each */
    readonly property var groups: [
        { name: "Temperature", icon: icons.temp,     kinds: ["cpu_temp", "gpu_temp", "coolant"] },
        { name: "Utilization", icon: icons.gauge,    kinds: ["cpu_load", "gpu_load"] },
        { name: "Readings",    icon: icons.pulse,    kinds: ["cpu", "gpu"] },
        { name: "Fan Speed",   icon: icons.fan,      kinds: ["fan", "pump"] },
        { name: "Clock",       icon: icons.clock,    kinds: ["time", "date"] },
        { name: "Text",        icon: icons.letters,  kinds: ["text"] },
        { name: "Logo",        icon: icons.cooler,   kinds: ["logo"] }
    ].map(function(g) { return { name: g.name, icon: g.icon, kinds: g.kinds.filter(function(k) { return editor.kinds.some(function(x) { return x.kind === k }) }) } })
     .filter(function(g) { return g.kinds.length > 0 })
    readonly property var group: one ? groups.find(function(g) { return g.kinds.indexOf(editor.one.kind) >= 0 }) || null : null
    function sensorName(kind) {
        return { cpu_temp: "CPU Temperature", gpu_temp: "GPU Temperature", coolant: "Liquid Temperature", cpu_load: "CPU Utilization", gpu_load: "GPU Utilization",
                 cpu: "CPU", gpu: "GPU", fan: "Cooler Fan", pump: "Pump" }[kind] || kindOf(kind).title
    }
    function turnInto(kind) { if(one && kind !== one.kind) change({ kind: kind, style: kindOf(kind).ring ? one.style : "number" }) }
    function startFrom(index) { remember(); start(screens.templates(key)[index]); send() }

    /* Tools down the left */
    Card {
        Layout.fillHeight: true; Layout.preferredWidth: px(72)
        Column {
            x: px(8); y: px(10)
            spacing: px(5)
            Tool { icon: icons.undo; tip: "Undo  (Ctrl+Z)"; enabled: editor.past.length > 0; onClicked: editor.undo() }
            Tool { icon: icons.letters; tip: "Add text"; enabled: editor.widgets.length < 24; onClicked: editor.add("text") }
            Tool { icon: icons.picture; tip: "Picture or GIF behind"; onClicked: editor.desk.pickFile(screens.browse(), true) }
            Tool { icon: icons.copy; tip: "Copy the chosen widget"; enabled: editor.one !== null; onClicked: editor.copy() }
            Tool { icon: icons.trash; tip: "Remove the chosen widget  (Delete)"; enabled: editor.one !== null; onClicked: editor.remove() }
            Tool { visible: editor.cooler.behind === true; icon: icons.close; tip: "Remove what is behind"; onClicked: screens.removeBehind(editor.key) }
        }
    }

    /* The screen on the canvas */
    Card {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: px(307)
        edge: theme.lineHi
        Flickable {
            id: table
            /* All of it, but no larger than is comfortable to look at */
            readonly property real fit: Math.min((width - 56) / editor.desk.panelWidth, (height - 40) / editor.desk.panelHeight, 880 / Math.max(editor.desk.panelWidth, editor.desk.panelHeight))
            readonly property real wide: Math.round(editor.desk.panelWidth * fit * editor.zoom)
            readonly property real high: Math.round(editor.desk.panelHeight * fit * editor.zoom)
            anchors.fill: parent; anchors.margins: 1
            clip: true
            contentWidth: Math.max(width, wide + px(72)); contentHeight: Math.max(height, high + px(51))
            boundsBehavior: Flickable.StopAtBounds
            interactive: editor.zoom > 1
            Repeater { model: Math.ceil(table.contentWidth / 48); Rectangle { x: index * 48; width: 1; height: table.contentHeight; color: theme.grid; opacity: 0.45 } }
            Repeater { model: Math.ceil(table.contentHeight / 48); Rectangle { y: index * 48; width: table.contentWidth; height: 1; color: theme.grid; opacity: 0.45 } }
            MouseArea { width: table.contentWidth; height: table.contentHeight; onClicked: editor.chosen = -1 }

            Rectangle {
                x: (table.contentWidth - width) / 2; y: (table.contentHeight - height) / 2
                width: table.wide; height: table.high
                radius: editor.cooler.screen && editor.cooler.screen.round ? width / 2 : 2
                color: "#050506"
                border.color: theme.accent
                border.width: stage.activeFocus ? 2 : 1

                Item {
                    id: stage
                    anchors.fill: parent; anchors.margins: 1
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Pane
                    Accessible.name: "Screen layout. Arrow keys move the chosen widget, Delete removes it"
                    Keys.onPressed: (e) => {
                        var step = e.modifiers & Qt.ShiftModifier ? 20 : 2
                        if(e.key === Qt.Key_Left) editor.nudge(-step, 0)
                        else if(e.key === Qt.Key_Right) editor.nudge(step, 0)
                        else if(e.key === Qt.Key_Up) editor.nudge(0, -step)
                        else if(e.key === Qt.Key_Down) editor.nudge(0, step)
                        else if(e.key === Qt.Key_Delete) editor.remove()
                        else if(e.key === Qt.Key_Z && (e.modifiers & Qt.ControlModifier)) editor.undo()
                        else return
                        e.accepted = true
                    }

                    Image { anchors.fill: parent; source: editor.desk.faceSource("custom"); cache: false; smooth: true; mipmap: true }
                    MouseArea { anchors.fill: parent; onClicked: { editor.chosen = -1; stage.forceActiveFocus() } }

                    /* By count, so the one being dragged stays in hand as they move */
                    Repeater {
                        model: editor.widgets.length
                        Rectangle {
                            id: piece
                            readonly property var box: editor.boxes[index] || ({ x: 0, y: 0, w: 0, h: 0 })
                            readonly property bool on: editor.chosen === index
                            x: box.x / 1000 * stage.width; y: box.y / 1000 * stage.height
                            width: box.w / 1000 * stage.width; height: box.h / 1000 * stage.height
                            color: "transparent"
                            border.color: on ? theme.accent : (grab.containsMouse ? Qt.rgba(1, 1, 1, 0.35) : "transparent")
                            Repeater {
                                model: piece.on ? 4 : 0
                                Rectangle { x: (index % 2) * piece.width - px(4); y: Math.floor(index / 2) * piece.height - px(4); width: px(8); height: px(8); radius: 1; color: theme.text; border.color: theme.accent }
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
                                function drop() { editor.guideX = -1; editor.guideY = -1 }
                                onPressed: (m) => {
                                    stage.forceActiveFocus()
                                    editor.chosen = index
                                    var at = mapToItem(stage, m.x, m.y)
                                    offX = editor.one.x - at.x / stage.width * 1000
                                    offY = editor.one.y - at.y / stage.height * 1000
                                    moved = false
                                }
                                onPositionChanged: (m) => {
                                    if(!pressed || !editor.one) return
                                    var at = mapToItem(stage, m.x, m.y)
                                    var to = screens.snap(editor.key, editor.widgets, index, at.x / stage.width * 1000 + offX, at.y / stage.height * 1000 + offY)
                                    editor.guideX = to.guideX; editor.guideY = to.guideY
                                    if(to.x === editor.one.x && to.y === editor.one.y) return
                                    if(!moved) { editor.remember(); moved = true }
                                    editor.set({ x: to.x, y: to.y })
                                }
                                onReleased: drop()
                                onCanceled: drop()
                            }
                        }
                    }

                    /* What it just lined up with */
                    Rectangle { visible: editor.guideX >= 0; x: editor.guideX / 1000 * parent.width; width: 1; height: parent.height; color: theme.accent }
                    Rectangle { visible: editor.guideY >= 0; y: editor.guideY / 1000 * parent.height; height: 1; width: parent.width; color: theme.accent }
                }
            }
        }
    }

    component Tool: Btn { variant: "ghost"; implicitWidth: px(56); implicitHeight: px(56) }
}
