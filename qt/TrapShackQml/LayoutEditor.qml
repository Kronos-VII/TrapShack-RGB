import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* A screen's own layout: drag the widgets on the picture of the screen, they
   snap into line; or put one in a usual spot with a click. Every change goes
   straight to the screen, and can be undone */
ColumnLayout {
    id: editor
    objectName: "layoutEditor"
    property var cooler
    property string source                  /* the preview, drawn exactly as the screen shows it */
    property real screenWidth: 1920
    property real screenHeight: 480
    property real zoom: 0.5

    property var widgets: []
    property int chosen: -1
    property var past: []                   /* undo */
    property real guideX: -1
    property real guideY: -1
    readonly property var one: chosen >= 0 && chosen < widgets.length ? widgets[chosen] : null
    readonly property var boxes: screens.widgetBoxes(cooler.key, widgets)

    spacing: 16

    function kindOf(name) { return screens.widgetKinds.find(function(k) { return k.kind === name }) || ({ title: "", ring: false }) }

    Component.onCompleted: {
        var saved = cooler.layout ? cooler.layout.widgets : []
        widgets = saved.length > 0 ? saved : screens.templates(cooler.key)[0].widgets
        if(saved.length > 0) screens.drawLayout(cooler.key, widgets); else send()
    }

    /* Straight into the preview; to the screen once it settles */
    function send() { screens.drawLayout(cooler.key, widgets); settle.restart() }
    Timer { id: settle; interval: 350; onTriggered: screens.showLayout(editor.cooler.key, editor.widgets, app.accent) }

    function remember() { past = past.concat([widgets]).slice(-50) }
    function undo() {
        if(past.length === 0) return
        widgets = past[past.length - 1]
        past = past.slice(0, -1)
        if(chosen >= widgets.length) chosen = -1
        send()
    }
    function put(widget) { widgets = widgets.map(function(w, i) { return i === chosen ? widget : w }); send() }
    function set(changes) { if(one) put(Object.assign({}, one, changes)) }
    function change(changes) { if(one) { remember(); set(changes) } }
    function paint(colour) {
        if(!one) return
        remember()
        var widget = Object.assign({}, one)
        if(colour === "") delete widget.colour; else widget.colour = colour
        put(widget)
    }
    function add(kind) {
        remember()
        widgets = widgets.concat([{ kind: kind, style: "number", x: 500, y: 500, size: kind === "date" ? 12 : kindOf(kind).ring ? 40 : 24 }])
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
        if(one) change({ x: Math.max(0, Math.min(1000, one.x + dx)), y: Math.max(0, Math.min(1000, one.y + dy)) })
    }

    /*---------------------------------------------------*\
    | The screen                                          |
    \*---------------------------------------------------*/
    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: Math.round(editor.screenWidth * editor.zoom) + 16
        implicitHeight: Math.round(editor.screenHeight * editor.zoom) + 16
        radius: editor.cooler.screen.round ? width / 2 : 18
        color: "#050507"
        border.color: stage.activeFocus ? theme.tint(0.5) : theme.lineHi

        Item {
            id: stage
            anchors.fill: parent; anchors.margins: 8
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

            Image { anchors.fill: parent; source: editor.source; cache: false; smooth: true }
            MouseArea { anchors.fill: parent; onClicked: { editor.chosen = -1; stage.forceActiveFocus() } }

            /* By count, so the one being dragged stays in hand as they move */
            Repeater {
                model: editor.widgets.length
                Rectangle {
                    readonly property var box: editor.boxes[index] || ({ x: 0, y: 0, w: 0, h: 0 })
                    readonly property bool on: editor.chosen === index
                    x: box.x / 1000 * stage.width; y: box.y / 1000 * stage.height
                    width: box.w / 1000 * stage.width; height: box.h / 1000 * stage.height
                    radius: 6
                    color: "transparent"
                    border.color: on ? theme.accent : (grab.containsMouse ? Qt.rgba(1, 1, 1, 0.35) : "transparent")
                    border.width: on ? 2 : 1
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
                            var to = screens.snap(editor.cooler.key, editor.widgets, index, at.x / stage.width * 1000 + offX, at.y / stage.height * 1000 + offY)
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

    /*---------------------------------------------------*\
    | Add, start from, background, undo                   |
    \*---------------------------------------------------*/
    Flow {
        Layout.fillWidth: true
        spacing: 8
        Dropdown {
            implicitWidth: 170
            menuWidth: 260
            model: screens.widgetKinds.map(function(k) { return { text: k.title, value: k.kind } })
            currentIndex: -1
            displayText: "Add a widget"
            Accessible.name: "Add a widget"
            onActivated: (i) => { editor.add(screens.widgetKinds[i].kind); currentIndex = -1 }
        }
        Dropdown {
            implicitWidth: 150
            model: screens.templates(editor.cooler.key).map(function(t) { return { text: t.title, value: t.title } })
            currentIndex: -1
            displayText: "Start from"
            Accessible.name: "Start from a ready-made layout"
            onActivated: (i) => { editor.remember(); editor.chosen = -1; editor.widgets = screens.templates(editor.cooler.key)[i].widgets; editor.send(); currentIndex = -1 }
        }
        Btn { implicitHeight: 36; text: editor.cooler.behind ? "Change background" : "Picture or GIF behind"; onClicked: { var f = screens.browse(); if(f) screens.setBehind(editor.cooler.key, f) } }
        Btn { implicitHeight: 36; visible: editor.cooler.behind === true; text: "Remove background"; variant: "ghost"; onClicked: screens.setBehind(editor.cooler.key, "") }
        Btn { implicitHeight: 36; text: "Undo"; variant: "ghost"; enabled: editor.past.length > 0; opacity: enabled ? 1 : 0.4; onClicked: editor.undo() }
    }

    /*---------------------------------------------------*\
    | The chosen widget                                   |
    \*---------------------------------------------------*/
    Text {
        visible: editor.one === null
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: "Drag anything on the screen above: it snaps to the middle, the edges and the other widgets. Click one to change its size, colour and spot."
        color: theme.text2; font.family: theme.body; font.pixelSize: 13
    }
    RowLayout {
        visible: editor.one !== null
        Layout.fillWidth: true
        spacing: 22

        /* The nine usual spots */
        Grid {
            Layout.alignment: Qt.AlignTop
            columns: 3; spacing: 4
            Repeater {
                model: ["Top left", "Top middle", "Top right", "Middle left", "Centre", "Middle right", "Bottom left", "Bottom middle", "Bottom right"]
                Rectangle {
                    width: 36; height: 32; radius: 8
                    color: spot.containsMouse ? theme.tint(0.2) : Qt.rgba(1, 1, 1, 0.05)
                    border.color: spot.containsMouse ? theme.tint(0.5) : theme.line
                    Rectangle { anchors.centerIn: parent; width: 6; height: 6; radius: 3; color: spot.containsMouse ? theme.accent : theme.text2 }
                    Clickable { id: spot; name: modelData; round: 8; anchors.fill: parent; onClicked: editor.change(screens.place(editor.cooler.key, editor.one, index % 3, Math.floor(index / 3))) }
                    Tip { visible: spot.containsMouse; text: modelData; delay: 300 }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text { Layout.fillWidth: true; text: editor.one ? editor.kindOf(editor.one.kind).title : ""; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Segmented {
                    visible: editor.one !== null && editor.kindOf(editor.one.kind).ring
                    options: [ { text: "Number", value: "number" }, { text: "Ring", value: "ring" } ]
                    current: editor.one ? editor.one.style : ""
                    onPicked: (v) => editor.change({ style: v })
                }
                Btn { icon: icons.trash; tip: "Remove"; variant: "ghost"; implicitHeight: 36; onClicked: editor.remove() }
            }
            TextField {
                id: words
                visible: editor.one !== null && editor.one.kind === "text"
                Layout.fillWidth: true
                Layout.maximumWidth: 360
                implicitHeight: 36
                maximumLength: 20                   /* the service takes 80 bytes, whatever the alphabet */
                placeholderText: "Your text"; placeholderTextColor: theme.muted
                color: theme.text; font.family: theme.body; font.pixelSize: 14
                leftPadding: 12
                selectByMouse: true
                Accessible.name: "Text"
                background: Rectangle { radius: 10; color: Qt.rgba(1, 1, 1, 0.045); border.color: words.activeFocus ? theme.tint(0.55) : theme.line }
                Binding on text { when: !words.activeFocus; value: editor.one && editor.one.text ? editor.one.text : "" }
                onActiveFocusChanged: if(activeFocus) editor.remember()
                onTextEdited: editor.set({ text: text })
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Text { text: "Size"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.preferredWidth: 46 }
                AccentSlider {
                    id: size
                    Layout.fillWidth: true
                    Layout.maximumWidth: 300
                    from: 5
                    Accessible.name: "Size"
                    onPressedChanged: if(pressed) editor.remember()
                    onMoved2: (v) => editor.set({ size: v })
                    Binding on value { when: !size.pressed; value: editor.one ? editor.one.size : 5 }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Text { text: "Colour"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.preferredWidth: 46 }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [""].concat(app.quickColors.map(function(c) { return c.color.toString() }))
                        Rectangle {
                            readonly property bool on: editor.one !== null && (editor.one.colour || "").toUpperCase() === modelData.toUpperCase()
                            width: modelData === "" ? 52 : 24; height: 24; radius: 12
                            color: modelData === "" ? Qt.rgba(1, 1, 1, 0.06) : modelData
                            border.color: on ? "#FFFFFF" : theme.line
                            border.width: on ? 2 : 1
                            Text { visible: modelData === ""; anchors.centerIn: parent; text: "Auto"; color: theme.text; font.family: theme.body; font.pixelSize: 11; font.weight: Font.DemiBold }
                            Clickable { name: modelData === "" ? "Automatic colour" : "Colour " + modelData; round: 12; anchors.fill: parent; onClicked: editor.paint(modelData) }
                        }
                    }
                }
            }
        }
    }
}
