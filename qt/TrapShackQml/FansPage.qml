import QtQuick
import QtQuick.Layouts

ScrollPage {
    id: page
    objectName: "fansPage"
    property string selId: ""
    readonly property var selected: {
        for(var i = 0; i < app.fans.length; i++) if(app.fans[i].id === selId) return app.fans[i]
        return app.fans.length > 0 ? app.fans[0] : null
    }
    /* Live summary of the preset: average speed, duty and where the curve sits now */
    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu })
    readonly property var pumps: app.fans.filter(function(f) { return f.pump })
    readonly property var fansOnly: app.fans.filter(function(f) { return !f.pump })
    readonly property int avgRpm: { var n = 0, t = 0; for(var i = 0; i < caseFans.length; i++) if(caseFans[i].rpm > 0) { t += caseFans[i].rpm; n++ } return n ? Math.round(t / n) : 0 }
    readonly property int avgDuty: { var n = 0, t = 0; for(var i = 0; i < caseFans.length; i++) if(caseFans[i].percent >= 0) { t += caseFans[i].percent; n++ } return n ? Math.round(t / n) : -1 }
    readonly property var presetPoints: (app.fanPreset && app.fanPreset !== "custom" && app.fanPreset !== "full") ? app.presetCurve(app.fanPreset, "cpu") : []
    function curveAt(points, t) {
        if(points.length === 0) return -1
        if(t <= points[0].t) return points[0].p
        for(var i = 1; i < points.length; i++) if(t <= points[i].t) { var a = points[i - 1], b = points[i]; return a.p + (b.p - a.p) * (t - a.t) / Math.max(1, b.t - a.t) }
        return points[points.length - 1].p
    }

    PageHeader {
        title: "Fan Control"
        subtitle: app.fansEnabled ? "Fans follow temperature smoothly. Graphics card fans stay with the card on presets."
                                  : "Fan control is off: your motherboard is in charge."
        actions: [
            Text { text: "Fan control"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 },
            Toggle { name: "Fan control"; checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on) }
        ]
    }

    /* Problem */
    Card {
        visible: app.fansProblem !== ""
        Layout.fillWidth: true
        implicitHeight: problemCol.implicitHeight + 44
        border.color: Qt.rgba(0.96, 0.62, 0.04, 0.35)
        ColumnLayout {
            id: problemCol
            anchors.fill: parent; anchors.margins: 22
            spacing: 6
            RowLayout {
                spacing: 10
                Icon { path: icons.alert; size: 20; color: "#F59E0B" }
                Text { text: app.fansProblem; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold }
            }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblemText; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
        }
    }

    /* Working, but with something worth knowing */
    RowLayout {
        visible: app.fansProblem === "" && app.fansNote !== ""
        Layout.fillWidth: true
        spacing: 10
        Icon { path: icons.alert; size: 16; color: "#F59E0B" }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansNote; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
    }

    /* Preset + temperatures */
    GridLayout {
        id: topRow
        Layout.fillWidth: true
        columnSpacing: 16
        rowSpacing: 16
        /* Narrow windows: the preset on its own row, CPU and GPU under it */
        columns: width < 900 ? 2 : 3
        visible: app.fansProblem === ""

        Card {
            Layout.fillWidth: true
            Layout.columnSpan: topRow.columns === 2 ? 2 : 1
            implicitHeight: 316
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 22
                spacing: 14
                Overline { text: "PRESET" }
                Segmented {
                    enabled: app.fansEnabled
                    opacity: app.fansEnabled ? 1 : 0.5
                    options: [
                        { text: "Quiet", value: "quiet" }, { text: "Balanced", value: "balanced" },
                        { text: "Performance", value: "performance" }, { text: "Full speed", value: "full" },
                        { text: "Custom", value: "custom" }
                    ]
                    current: app.fanPreset
                    onPicked: (v) => app.setFanPreset(v)
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                    text: app.fanPreset === "quiet" ? "Near silent and cool enough. Ramps gently and ignores short spikes."
                        : app.fanPreset === "balanced" ? "Quiet at idle, cool while gaming."
                        : app.fanPreset === "performance" ? "Cooler under load, reacts fast."
                        : app.fanPreset === "full" ? "Every case fan at 100%."
                        : "Your own curves for each fan."
                }
                /* Live: the preset's curve with where you are on it, and the numbers */
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 18
                    Canvas {
                        id: mini
                        visible: page.presetPoints.length > 0 && app.fansEnabled
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 56
                        property var pts: page.presetPoints
                        property real now: app.cpuTemp
                        property color tint: theme.accent
                        property real phase: theme.cycling ? theme.phase : 0
                        onPhaseChanged: requestPaint()
                        onPtsChanged: requestPaint(); onNowChanged: requestPaint(); onTintChanged: requestPaint(); onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        onPaint: {
                            var c = getContext("2d"); c.reset()
                            if(pts.length === 0) return
                            var w = width, h = height - 4
                            function X(t) { return (t - 20) / 80 * w }
                            function Y(p) { return 2 + h - p / 100 * h }
                            c.save()
                            c.beginPath(); c.moveTo(0, Y(page.curveAt(pts, 20)))
                            for(var t = 20; t <= 100; t += 2) c.lineTo(X(t), Y(page.curveAt(pts, t)))
                            c.lineTo(w, h + 2); c.lineTo(0, h + 2); c.closePath(); c.clip()
                            c.fillStyle = theme.wash(c, w, 0.24); c.fillRect(0, 0, w, h + 2)
                            var fade = c.createLinearGradient(0, 0, 0, h)
                            fade.addColorStop(0, Qt.rgba(0, 0, 0, 0)); fade.addColorStop(1, Qt.rgba(0, 0, 0, 1))
                            c.globalCompositeOperation = "destination-out"; c.fillStyle = fade; c.fillRect(0, 0, w, h + 2)
                            c.restore()
                            c.strokeStyle = Qt.rgba(1, 1, 1, 0.06); c.lineWidth = 1
                            for(var g = 1; g < 4; g++) { c.beginPath(); c.moveTo(0, Y(g * 25)); c.lineTo(w, Y(g * 25)); c.stroke() }
                            c.beginPath(); c.moveTo(0, Y(page.curveAt(pts, 20)))
                            for(t = 20; t <= 100; t += 2) c.lineTo(X(t), Y(page.curveAt(pts, t)))
                            c.strokeStyle = theme.wash(c, w, 1); c.lineWidth = 2; c.stroke()
                            if(now > 0) {
                                var px = X(Math.max(20, Math.min(100, now))), py = Y(page.curveAt(pts, now))
                                c.fillStyle = Qt.rgba(tint.r, tint.g, tint.b, 0.25); c.beginPath(); c.arc(px, py, 9, 0, Math.PI * 2); c.fill()
                                c.fillStyle = "#FFFFFF"; c.beginPath(); c.arc(px, py, 4, 0, Math.PI * 2); c.fill()
                            }
                        }
                    }
                    Item { visible: !mini.visible; Layout.fillWidth: true }
                    ColumnLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 6
                        Repeater {
                            model: [
                                { k: "Average speed", v: page.avgRpm > 0 ? page.avgRpm.toLocaleString(Qt.locale(), "f", 0) + " RPM" : "—" },
                                { k: "Fans running at", v: page.avgDuty >= 0 ? page.avgDuty + "%" : "—" },
                                { k: "CPU right now", v: app.cpuTemp > 0 ? Math.round(app.cpuTemp) + "°C" : "—" }
                            ]
                            ColumnLayout {
                                spacing: 1
                                Text { text: modelData.k; color: theme.muted; font.family: theme.body; font.pixelSize: 11 }
                                Text { text: modelData.v; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.Bold; font.features: { "tnum": 1 } }
                            }
                        }
                    }
                }
                RowLayout {
                    spacing: 14
                    Toggle { name: "Match fan speeds"; checked: app.fanSync; onToggled: (on) => app.setFanSync(on) }
                    Text { text: "Match fan speeds"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                    Text { text: "slows faster fans to the slowest"; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                }
            }
        }

        Repeater {
            model: [
                { name: "CPU", t: app.cpuTemp, detail: app.cpuName },
                { name: "GPU", t: app.gpuTemp, detail: app.gpuName }
            ]
            Card {
                Layout.preferredWidth: topRow.columns === 2 ? -1 : 210
                Layout.fillWidth: topRow.columns === 2
                Layout.fillHeight: true
                implicitHeight: topRow.columns === 2 ? 220 : 316
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 16
                    spacing: 6
                    Item { Layout.fillHeight: true }
                    Ring {
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: 118; implicitHeight: 118; thickness: 10; labelSize: 26
                        value: modelData.t / 100
                        color: theme.tempColor(modelData.t)
                        label: modelData.t > 0 ? Math.round(modelData.t) + "°" : "—"
                    }
                    Text { Layout.alignment: Qt.AlignHCenter; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
                    Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: modelData.detail; color: theme.text2; font.family: theme.body; font.pixelSize: 11; elide: Text.ElideRight }
                    Item { Layout.fillHeight: true }
                }
            }
        }
    }

    /* Fans: pick one on the left, shape it on the right */
    RowLayout {
        id: split
        Layout.fillWidth: true
        visible: app.fans.length > 0
        spacing: 16

        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: split.width < 1000 ? 300 : 360
            Layout.maximumWidth: Layout.preferredWidth
            Layout.alignment: Qt.AlignTop
            spacing: 8
            /* Pumps first, on their own: they keep the liquid moving
               and never drop below a safe speed */
            Overline { visible: page.pumps.length > 0; text: page.pumps.length === 1 ? "PUMP" : "PUMPS"; Layout.bottomMargin: 4 }
            Repeater {
                model: page.pumps
                FanRow {
                    Layout.fillWidth: true
                    fan: modelData
                    selected: page.selected && page.selected.id === modelData.id
                    onClicked: page.selId = modelData.id
                }
            }
            Overline { text: "YOUR FANS"; Layout.topMargin: page.pumps.length > 0 ? 14 : 0; Layout.bottomMargin: 4 }
            Repeater {
                model: page.fansOnly
                FanRow {
                    Layout.fillWidth: true
                    fan: modelData
                    selected: page.selected && page.selected.id === modelData.id
                    onClicked: page.selId = modelData.id
                }
            }
        }

        CurveCard {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            fan: page.selected
        }
    }
}
