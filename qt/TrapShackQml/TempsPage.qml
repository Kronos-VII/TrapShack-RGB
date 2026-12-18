import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* Temps: the four readings that matter, the last half hour of them, and
   every reading the app has with the highest it has been */
Item {
    id: page

    readonly property real margin: width < 1000 ? 24 : 40

    /* Every reading, for the list */
    readonly property var sensors: {
        var list = [
            { key: "cpu",     name: app.cpuName !== "" ? app.cpuName : "CPU",  value: app.cpuTemp,    unit: "°C", hot: 85 },
            { key: "gpu",     name: app.gpuName !== "" ? app.gpuName : "Graphics card", value: app.gpuTemp, unit: "°C", hot: 83 },
            { key: "liquid",  name: "Liquid",            value: app.liquidTemp, unit: "°C", hot: 45 },
            { key: "cpuLoad", name: "CPU load",          value: app.cpuLoad,    unit: "%",  hot: 101 },
            { key: "gpuLoad", name: "Graphics card load", value: app.gpuLoad,   unit: "%",  hot: 101 }
        ]
        for(var i = 0; i < app.fans.length; i++) {
            var f = app.fans[i]
            if(!f.hasRpm) continue
            list.push({ key: "fan:" + f.id, name: f.name, value: f.rpm, unit: "RPM", hot: 1e9 })
        }
        return list.filter(function(s) { return s.value > 0 || root.highest[s.key] > 0 })
    }

    Flickable {
        id: scroller
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 24 + root.pageFoot
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            bottomPadding: root.pageFoot
            policy: scroller.contentHeight > scroller.height + 1 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: 4; radius: 2; color: Qt.rgba(1, 1, 1, 0.16) }
        }

        ColumnLayout {
            id: column
            width: Math.min(scroller.width - page.margin * 2, root.pageMax)
            x: (scroller.width - width) / 2
            y: 16
            spacing: 32

            PageHeader {
                title: "Temps"
                subtitle: "What your PC is running at now, the last half hour, and the highest each reading has been."
            }

            /*-----------------------------------------------*\
            | Four large readings                             |
            \*-----------------------------------------------*/
            GridLayout {
                Layout.fillWidth: true
                columns: page.width < 900 ? 2 : 4
                rowSpacing: 24
                columnSpacing: 24
                Big { label: "CPU";    value: app.cpuTemp;    unit: "°C"; hot: app.cpuTemp >= 85 }
                Big { label: "GPU";    value: app.gpuTemp;    unit: "°C"; hot: app.gpuTemp >= 83 }
                Big { label: "LIQUID"; value: app.liquidTemp; unit: "°C"; hot: app.liquidTemp >= 45 }
                Big { label: "CPU LOAD"; value: app.cpuLoad;  unit: "%" }
            }

            /*-----------------------------------------------*\
            | The last half hour                              |
            \*-----------------------------------------------*/
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 20
                    Text { Layout.fillWidth: true; text: "LAST 30 MINUTES"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
                    Key { label: "CPU"; shade: theme.text }
                    Key { label: "GPU"; shade: theme.text2 }
                    Key { visible: app.liquidTemp > 0; label: "LIQUID"; shade: theme.text3 }
                }
                Canvas {
                    id: graph
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    property var points: root.history
                    property color c1: theme.text
                    property color c2: theme.text2
                    property color c3: theme.text3
                    property color grid: theme.line
                    property string mono: theme.mono
                    onPointsChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onPaint: {
                        var c = getContext("2d"); c.reset()
                        var left = 36, top = 8, w = width - left, h = height - 20
                        /* Scale: whole tens around what was seen */
                        var lo = 1e9, hi = -1e9
                        for(var i = 0; i < points.length; i++) {
                            var p = points[i]
                            var vals = [p.cpu, p.gpu, p.liquid]
                            for(var k = 0; k < 3; k++) if(vals[k] > 0) { lo = Math.min(lo, vals[k]); hi = Math.max(hi, vals[k]) }
                        }
                        if(hi < lo) { lo = 30; hi = 70 }
                        lo = Math.floor((lo - 2) / 10) * 10; hi = Math.ceil((hi + 2) / 10) * 10
                        if(hi - lo < 20) hi = lo + 20

                        c.font = "11px '" + mono + "'"
                        c.fillStyle = c3
                        c.textAlign = "right"; c.textBaseline = "middle"
                        for(var g = 0; g <= 4; g++) {
                            var y = Math.round(top + (1 - g / 4) * (h - top)) + 0.5
                            c.strokeStyle = grid; c.lineWidth = 1
                            c.beginPath(); c.moveTo(left, y); c.lineTo(width, y); c.stroke()
                            c.fillText(Math.round(lo + g / 4 * (hi - lo)), left - 8, y)
                        }
                        c.textAlign = "left"; c.textBaseline = "top"
                        c.fillText("-30 min", left, h + 6)
                        c.textAlign = "right"
                        c.fillText("now", width, h + 6)

                        var now = Date.now(), span = root.historySpan
                        function line(field, colour) {
                            c.strokeStyle = colour; c.lineWidth = 2; c.lineJoin = "round"
                            c.beginPath()
                            var started = false
                            for(var i = 0; i < points.length; i++) {
                                var v = points[i][field]
                                if(!(v > 0)) { started = false; continue }
                                var x = left + w * (1 - (now - points[i].t) / span)
                                var y = top + (1 - (v - lo) / (hi - lo)) * (h - top)
                                if(!started) { c.moveTo(x, y); started = true } else c.lineTo(x, y)
                            }
                            c.stroke()
                        }
                        line("liquid", c3); line("gpu", c2); line("cpu", c1)
                    }
                    Text {
                        visible: graph.points.length < 2
                        anchors.centerIn: parent
                        text: "Collecting readings…"
                        color: theme.muted; font.family: theme.body; font.pixelSize: 13
                    }
                }
            }

            /*-----------------------------------------------*\
            | Every reading                                   |
            \*-----------------------------------------------*/
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    Text { Layout.fillWidth: true; text: "ALL READINGS"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
                    Text { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: "NOW"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
                    Text { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: "HIGHEST"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
                }
                Repeater {
                    model: page.sensors
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: 40
                        Rectangle { width: parent.width; height: 1; color: theme.line }
                        RowLayout {
                            anchors.fill: parent
                            Text { Layout.fillWidth: true; text: modelData.name; color: theme.text2; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight }
                            Text {
                                Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight
                                text: modelData.value > 0 ? Math.round(modelData.value) + " " + modelData.unit : "--"
                                color: modelData.value >= modelData.hot ? theme.accent : theme.text
                                font.family: theme.mono; font.pixelSize: 14
                            }
                            Text {
                                Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight
                                readonly property real peak: Math.max(root.highest[modelData.key] || 0, modelData.value)
                                text: peak > 0 ? Math.round(peak) + " " + modelData.unit : "--"
                                color: theme.text3
                                font.family: theme.mono; font.pixelSize: 14
                            }
                        }
                    }
                }
                Text {
                    visible: page.sensors.length === 0
                    topPadding: 12
                    text: "No readings yet. They come from the fan service; it may still be starting."
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                }
            }
        }
    }

    /* A large reading: label, then the number */
    component Big: Column {
        property string label
        property real value: 0
        property string unit
        property bool hot: false
        Layout.fillWidth: true
        spacing: 8
        Text { text: parent.label; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
        Row {
            spacing: 8
            Text {
                id: num
                text: parent.parent.value > 0 ? Math.round(parent.parent.value) : "--"
                color: parent.parent.hot ? theme.accent : theme.text
                font.family: theme.mono; font.pixelSize: 42; font.weight: Font.ExtraLight
            }
            Text { anchors.baseline: num.baseline; text: parent.parent.unit; color: theme.text3; font.family: theme.mono; font.pixelSize: 16 }
        }
    }

    /* The colour of a line in the graph */
    component Key: Row {
        property string label
        property color shade
        spacing: 8
        Rectangle { width: 16; height: 2; anchors.verticalCenter: parent.verticalCenter; color: parent.shade }
        Text { text: parent.label; color: theme.text2; font.family: theme.mono; font.pixelSize: 11 }
    }
}
