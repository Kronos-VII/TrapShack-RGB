import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Controls.Basic
import TrapShack 1.0

/* One fan, shaped: how it's run, what it follows, and its curve.
   Drag any point to make the curve your own; the glowing dot is
   where the fan is right now */
Card {
    id: card
    property var fan
    property bool renaming: false
    onFanChanged: if(!fan || fan.id !== shownId) { renaming = false; shownId = fan ? fan.id : "" }
    property string shownId: ""
    implicitHeight: col.implicitHeight + 44

    readonly property string mode: fan ? (fan.mode === "" ? "preset" : fan.mode) : "preset"
    readonly property string source: fan && fan.source !== "" ? fan.source : "cpu"
    /* Following the liquid only once a cooler reports it; until then the
       engine follows the CPU and graphics card, and so does the dot */
    readonly property bool onLiquid: source === "liquid" && app.liquidTemp > 0
    readonly property bool waitingForLiquid: source === "liquid" && !onLiquid
    readonly property real temp: onLiquid ? app.liquidTemp
                               : source === "gpu" ? app.gpuTemp
                               : source === "max" || source === "liquid" ? Math.max(app.cpuTemp, app.gpuTemp) : app.cpuTemp
    readonly property real percent: fan ? fan.percent : 0
    readonly property bool driverOwned: fan && fan.gpu && fan.cardAuto && mode === "preset"

    /* The curve shown: the fan's own, or its preset's */
    property var editPoints: null
    readonly property var points: {
        if(editPoints) return editPoints
        if(fan && mode === "curve" && fan.curve && fan.curve.length >= 2) return fan.curve
        return presetPoints(source)
    }

    readonly property string preset: fan && fan.preset ? fan.preset : app.fanPreset
    /* A cooler on the Screens page runs with fan control off too */
    readonly property bool adjustable: app.fansEnabled || (fan && fan.ownSwitch === true)
    function presetPoints(follows) { return app.presetCurve(preset, fan && fan.pump && follows === "liquid" ? "pump" : follows) }

    /* Chart scale: liquid sits far below the CPU, so it gets its own */
    readonly property bool liquidScale: source === "liquid"
    readonly property real tMin: 20
    readonly property real tMax: liquidScale ? 60 : 100
    function px(t) { return (t - tMin) / (tMax - tMin) * chart.width }
    function py(p) { return chart.height - p / 100 * chart.height }

    ColumnLayout {
        id: col
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.margins: 22
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                RowLayout {
                    spacing: 4
                    visible: !card.renaming
                    Text { text: card.fan ? card.fan.name : ""; color: theme.text; font.family: theme.body; font.pixelSize: 16; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.maximumWidth: 320 }
                    Btn { icon: icons.edit; tip: "Rename"; variant: "ghost"; implicitHeight: 30; implicitWidth: 30; onClicked: card.renaming = true }
                }
                TextField {
                    id: nameField
                    visible: card.renaming
                    Layout.preferredWidth: 280
                    implicitHeight: 34
                    color: theme.text
                    font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold
                    leftPadding: 10
                    selectByMouse: true
                    maximumLength: 40
                    placeholderText: card.fan ? card.fan.autoName : ""
                    placeholderTextColor: theme.muted
                    Accessible.name: "Fan name"
                    background: Rectangle { radius: theme.rSmall; color: theme.bg0; border.color: nameField.activeFocus ? theme.accent : theme.line }
                    onVisibleChanged: if(visible) { text = card.fan ? card.fan.name : ""; forceActiveFocus(); selectAll() }
                    onAccepted: { if(card.fan) app.renameFan(card.fan.id, text); card.renaming = false }
                    onActiveFocusChanged: if(!activeFocus && visible) card.renaming = false
                    Keys.onEscapePressed: card.renaming = false
                }
                Text { text: card.renaming ? "Enter saves. Leave it empty for the fan's own name." : (card.fan ? card.fan.hardware : ""); color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
            }
            Btn { icon: icons.chevron; tip: "Move up the list"; variant: "ghost"; implicitHeight: 34; implicitWidth: 34; rotation: 180; onClicked: if(card.fan) app.moveFan(card.fan.id, -1) }
            Btn { icon: icons.chevron; tip: "Move down the list"; variant: "ghost"; implicitHeight: 34; implicitWidth: 34; onClicked: if(card.fan) app.moveFan(card.fan.id, 1) }
            ColumnLayout {
                spacing: 0
                Text {
                    Layout.alignment: Qt.AlignRight
                    text: card.fan && card.fan.hasRpm && card.fan.rpm >= 0 ? Math.round(card.fan.rpm).toLocaleString(Qt.locale(), "f", 0) : "—"
                    color: theme.text; font.family: theme.mono; font.pixelSize: 28; font.weight: Font.Light
                }
                Text { Layout.alignment: Qt.AlignRight; text: "RPM"; color: theme.text3; font.family: theme.mono; font.pixelSize: 11 }
            }
            Btn { text: "Identify"; variant: "ghost"; implicitHeight: 34; onClicked: if(card.fan) app.identifyFan(card.fan.id) }
        }

        /* How it's run, and what it follows: side by side when there
           is room, the follow choice on its own line when there isn't */
        GridLayout {
            Layout.fillWidth: true
            columns: width >= modes.implicitWidth + follows.implicitWidth + 24 ? 3 : 1
            columnSpacing: 12
            rowSpacing: 10
            Segmented {
                id: modes
                enabled: card.adjustable
                opacity: enabled ? 1 : 0.5
                options: [
                    { text: "Preset", value: "preset" }, { text: "Custom curve", value: "curve" },
                    { text: "Fixed", value: "fixed" }, { text: "Motherboard", value: "auto" }
                ]
                current: card.mode
                onPicked: (v) => {
                    if(!card.fan) return
                    if(v === "fixed") app.setFanFixed(card.fan.id, Math.round(card.fan.fixed))
                    else app.setFanMode(card.fan.id, v, v === "curve" ? card.points : [])
                }
            }
            Item { visible: parent.columns > 1; Layout.fillWidth: true }
            Dropdown {
                id: follows
                visible: card.mode === "preset" || card.mode === "curve"
                enabled: card.adjustable
                implicitWidth: 190
                /* The liquid is offered once a cooler reports it */
                readonly property var choices: {
                    var list = [{ text: "Follows the CPU", value: "cpu" }, { text: "Follows the GPU", value: "gpu" }, { text: "Follows the hotter", value: "max" }]
                    if(app.liquidTemp > 0 || card.source === "liquid") list.push({ text: "Follows the liquid", value: "liquid" })
                    return list
                }
                model: choices
                currentIndex: Math.max(0, choices.findIndex(function(c) { return c.value === card.source }))
                onActivated: (i) => {
                    if(!card.fan) return
                    var next = choices[i].value
                    app.setFanFollow(card.fan.id, next)
                    /* An own curve is drawn on one scale: switching to or
                       from the liquid starts it again from that scale's preset */
                    if(card.mode === "curve" && (next === "liquid") !== (card.source === "liquid"))
                        app.setFanMode(card.fan.id, "curve", card.presetPoints(next))
                }
            }
        }

        /*-------------------------------------------*\
        | The chart                                   |
        \*-------------------------------------------*/
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 300
            Layout.leftMargin: 34; Layout.bottomMargin: 22

            Item {
                id: chart
                anchors.fill: parent
                opacity: card.mode === "auto" || card.driverOwned ? 0.35 : 1
                Behavior on opacity { NumberAnimation { duration: 200 } }

                /* Grid and labels */
                Repeater {
                    model: [0, 25, 50, 75, 100]
                    Item {
                        Rectangle { x: 0; y: card.py(modelData); width: chart.width; height: 1; color: Qt.rgba(1, 1, 1, modelData === 0 ? 0.12 : 0.05) }
                        Text { x: -34; y: card.py(modelData) - 7; width: 28; horizontalAlignment: Text.AlignRight; text: modelData + "%"; color: theme.muted; font.family: theme.body; font.pixelSize: 10; font.features: { "tnum": 1 } }
                    }
                }
                Repeater {
                    model: card.liquidScale ? [20, 30, 40, 50, 60] : [20, 40, 60, 80, 100]
                    Item {
                        Rectangle { x: card.px(modelData); y: 0; width: 1; height: chart.height; color: Qt.rgba(1, 1, 1, 0.04) }
                        Text { x: card.px(modelData) - 14; y: chart.height + 8; width: 28; horizontalAlignment: Text.AlignHCenter; text: modelData + "°"; color: theme.text3; font.family: theme.mono; font.pixelSize: 10 }
                    }
                }

                /* Hot zone */
                Rectangle { x: card.px(80); y: 0; width: chart.width - card.px(80); height: chart.height; color: Qt.rgba(1, 1, 1, 0.025) }

                /* The curve: filled underneath, then the line */
                Shape {
                    anchors.fill: parent
                    ShapeClip { }
                    visible: card.mode !== "fixed"
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillColor: Qt.rgba(1, 1, 1, 0.04)
                        PathPolyline { path: card.fillPath(chart.width, chart.height) }
                    }
                    ShapePath {
                        strokeColor: theme.text; strokeWidth: 2; fillColor: "transparent"
                        joinStyle: ShapePath.RoundJoin; capStyle: ShapePath.RoundCap
                        strokeStyle: card.mode === "curve" || card.editPoints ? ShapePath.SolidLine : ShapePath.DashLine
                        dashPattern: [4, 3]
                        PathPolyline { path: card.linePath(chart.width, chart.height) }
                    }
                }

                /* Fixed speed: a flat line */
                Rectangle {
                    visible: card.mode === "fixed"
                    x: 0; width: chart.width; height: 2
                    y: card.py(card.fan ? card.fan.fixed : 50) - 1
                    color: theme.text
                }

                /* Now: a line at the current temperature and a glowing dot */
                Rectangle { visible: card.temp > 0 && !card.waitingForLiquid; x: card.px(Math.max(card.tMin, Math.min(card.tMax, card.temp))); y: 0; width: 1; height: chart.height; color: Qt.rgba(1, 1, 1, 0.18) }
                Item {
                    visible: card.temp > 0 && card.percent >= 0 && !card.waitingForLiquid
                    x: card.px(Math.max(card.tMin, Math.min(card.tMax, card.temp)))
                    y: card.py(Math.max(0, Math.min(100, card.percent)))
                    Behavior on x { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }
                    Behavior on y { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }
                    Rectangle { anchors.centerIn: parent; width: 10; height: 10; radius: 5; color: theme.accent }
                    Rectangle {
                        anchors.bottom: parent.top; anchors.bottomMargin: 14; anchors.horizontalCenter: parent.horizontalCenter
                        implicitWidth: nowText.implicitWidth + 16; implicitHeight: 24; radius: theme.rSmall
                        color: theme.bg2
                        Text { id: nowText; anchors.centerIn: parent; text: Math.round(card.temp) + "°  " + Math.round(card.percent) + "%"; color: theme.text; font.family: theme.mono; font.pixelSize: 11 }
                    }
                }

                /* Points you can drag */
                Repeater {
                    model: card.mode === "fixed" ? 0 : card.points.length
                    Item {
                        id: handle
                        readonly property var pt: card.points[index]
                        x: card.px(pt.t); y: card.py(pt.p)
                        Rectangle {
                            anchors.centerIn: parent
                            width: hm.containsMouse || hm.pressed ? 18 : 14; height: width; radius: width / 2
                            color: theme.bg0; border.color: theme.text; border.width: 2
                            Behavior on width { NumberAnimation { duration: 100 } }
                        }
                        MouseArea {
                            id: hm
                            x: -14; y: -14; width: 28; height: 28
                            enabled: card.adjustable && card.mode !== "auto"
                            hoverEnabled: true
                            cursorShape: Qt.SizeAllCursor
                            onPressed: card.editPoints = card.points.map(function(p) { return { t: p.t, p: p.p } })
                            onPositionChanged: (m) => {
                                if(!pressed) return
                                var pos = mapToItem(chart, m.x, m.y)
                                var pts = card.editPoints.slice()
                                var lo = index > 0 ? pts[index - 1].t + 2 : card.tMin
                                var hi = index < pts.length - 1 ? pts[index + 1].t - 2 : card.tMax
                                var t = card.tMin + pos.x / chart.width * (card.tMax - card.tMin)
                                var p = (chart.height - pos.y) / chart.height * 100
                                pts[index] = { t: Math.round(Math.max(lo, Math.min(hi, t))), p: Math.round(Math.max(0, Math.min(100, p))) }
                                card.editPoints = pts
                            }
                            onReleased: {
                                if(card.fan && card.editPoints) app.setFanCurve(card.fan.id, card.editPoints)
                                releaseHold.restart()
                            }
                        }
                        Rectangle {
                            visible: hm.pressed
                            anchors.bottom: parent.top; anchors.bottomMargin: 16; anchors.horizontalCenter: parent.horizontalCenter
                            implicitWidth: dragText.implicitWidth + 16; implicitHeight: 24; radius: theme.rSmall
                            color: theme.bg2
                            Text { id: dragText; anchors.centerIn: parent; text: Math.round(handle.pt.t) + "°  " + Math.round(handle.pt.p) + "%"; color: theme.text; font.family: theme.mono; font.pixelSize: 11 }
                        }
                    }
                }
            }

            /* Keep the edited shape until the fan engine reports it back */
            Timer { id: releaseHold; interval: 1500; onTriggered: card.editPoints = null }

            Text {
                anchors.centerIn: parent
                visible: card.mode === "auto" || card.driverOwned
                text: card.driverOwned ? "The graphics card runs this fan on presets" : "Your motherboard runs this fan"
                color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold
            }
        }

        /* Fixed speed slider */
        RowLayout {
            visible: card.mode === "fixed"
            Layout.fillWidth: true
            spacing: 12
            Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
            AccentSlider {
                id: fixedSlider
                Layout.fillWidth: true
                value: card.fan ? card.fan.fixed : 50
                onMoved2: (v) => fixedSend.restart()
            }
            Text { text: Math.round(fixedSlider.value) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; Layout.preferredWidth: 40; font.features: { "tnum": 1 } }
            Timer { id: fixedSend; interval: 250; onTriggered: if(card.fan) app.setFanFixed(card.fan.id, Math.round(fixedSlider.value)) }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted; font.family: theme.body; font.pixelSize: 12
            text: card.waitingForLiquid && card.mode !== "fixed" && card.mode !== "auto"
                    ? "No liquid reading from the cooler right now, so this fan follows the CPU and graphics card until there is."
                : card.mode === "preset" ? (card.fan && card.fan.pump ? "Steady on the " + card.preset + " preset, with more flow once it gets hot. Drag a point to give this pump its own curve."
                                                                     : "Following the " + card.preset + " preset. Drag a point to give this fan its own curve.")
                : card.mode === "curve" ? "Your own curve. Drag the points; changes apply when you let go."
                : card.mode === "fixed" ? "Always this speed, whatever the temperature."
                : "Fan control leaves this fan alone."
        }
    }

    /* Polylines for the chart, extended flat to both edges */
    function linePath(w, h) {
        var pts = points, out = []
        if(!pts || pts.length === 0) return out
        out.push(Qt.point(0, py(pts[0].p)))
        for(var i = 0; i < pts.length; i++) out.push(Qt.point(px(Math.max(tMin, Math.min(tMax, pts[i].t))), py(pts[i].p)))
        out.push(Qt.point(w, py(pts[pts.length - 1].p)))
        return out
    }
    function fillPath(w, h) {
        var out = linePath(w, h)
        if(out.length === 0) return out
        out.push(Qt.point(w, h)); out.push(Qt.point(0, h))
        return out
    }
}
