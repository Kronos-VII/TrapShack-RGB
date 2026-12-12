import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Home: one glance, one click. Your PC as it is lit now, with every effect
   and scene behind one button; how cool it runs; your looks in a row */
Item {
    id: page

    readonly property var parts: app.lookTitle.split(" · ")
    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu })
    readonly property int avgRpm: {
        var n = 0, sum = 0
        for(var i = 0; i < caseFans.length; i++) if(caseFans[i].hasRpm && caseFans[i].rpm > 0) { n++; sum += caseFans[i].rpm }
        return n > 0 ? Math.round(sum / n) : 0
    }
    readonly property int avgDuty: {
        var n = 0, sum = 0
        for(var i = 0; i < caseFans.length; i++) if(caseFans[i].percent >= 0) { n++; sum += caseFans[i].percent }
        return n > 0 ? Math.round(sum / n) : -1
    }
    readonly property int hovered: picker.hovered
    readonly property bool previewing: hovered >= 0 && hovered !== app.effect

    /* The right column is a third of the width */
    readonly property real side: Math.max(330, Math.round((width - margin * 2 - 18) / 3))

    /*---------------------------------------------------*\
    | Small windows (laptops, display scaling): the cards  |
    | stack instead of squeezing, and the page scrolls     |
    | when it's taller than the window                     |
    \*---------------------------------------------------*/
    readonly property bool narrow: width < 1120
    readonly property real margin: width < 1000 ? 28 : 56
    readonly property real minRow1: narrow ? 0 : 430
    readonly property real needed: narrow ? (14 + 420 + 18 + 330 + 18 + 132 + 24) : (14 + minRow1 + 18 + 132 + 6)

    Flickable {
        id: scroller
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height - root.dockInset, page.needed) + root.dockInset
        clip: true
        interactive: contentHeight > height + 1
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            bottomPadding: root.dockInset
            policy: scroller.contentHeight > scroller.height + 1 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.18) }
        }

    ColumnLayout {
        /* Tall windows: the cards stop growing and sit in the middle */
        readonly property real room: scroller.contentHeight - 14 - 6 - root.dockInset
        width: Math.min(scroller.width - page.margin * 2, root.pageMax)
        height: Math.min(room, 1000)
        x: (scroller.width - width) / 2; y: 14 + (room - height) / 2
        spacing: 18

        /*===============================================*\
        | Row 1: Lighting | Cooling                       |
        \*===============================================*/
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: !page.narrow
            Layout.minimumHeight: page.minRow1
            columns: page.narrow ? 1 : 2
            rowSpacing: 18
            columnSpacing: 18

            /*-------------------------------------------*\
            | Lighting                                    |
            \*-------------------------------------------*/
            Card {
                id: lightCard
                Layout.fillWidth: true
                Layout.fillHeight: !page.narrow
                Layout.preferredHeight: page.narrow ? 420 : -1
                /* The PC is square */
                readonly property real pcHeight: Math.max(220, Math.min(580, height - 24, width * 0.47))

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 26
                    spacing: 34

                    /* Your PC, lit by your lighting */
                    Item {
                        Layout.preferredWidth: lightCard.pcHeight
                        Layout.fillHeight: true
                        PcScene {
                            id: pcView
                            anchors.centerIn: parent
                            height: lightCard.pcHeight
                            width: height
                            effect: page.previewing ? page.hovered : app.effect
                            color: app.color
                            brightness: page.previewing ? 100 : (app.isOn ? Math.max(25, app.brightness) : 0)
                            speed: page.previewing ? 50 : app.speed
                            rpm: page.avgRpm
                            cpuTemp: app.cpuTemp > 0 ? Math.round(app.cpuTemp) : 0
                            animate: Qt.application.state === Qt.ApplicationActive || app.demo
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 0

                        Item { Layout.fillHeight: true; Layout.minimumHeight: 14; Layout.preferredHeight: 14 }
                        Overline { text: page.previewing ? "PREVIEW" : "YOUR PC"; color: page.previewing ? theme.accent : theme.muted }

                        /* The look: the effect in white, the colour in its own colour */
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            textFormat: Text.StyledText
                            text: page.parts.length > 1
                                  ? page.parts[0] + " <font color='" + app.color + "'>" + page.parts.slice(1).join(" ") + "</font>"
                                  : app.lookTitle
                            color: theme.text
                            font.family: theme.display
                            font.pixelSize: Math.round(Math.max(30, Math.min(48, lightCard.height * 0.095)))
                            font.weight: Font.Bold
                            font.letterSpacing: -1
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            opacity: app.isOn ? 1 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 200 } }
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: !app.isOn ? "Lights are off. Press the power button below to bring them back."
                                  : (picker.current ? picker.current.description : app.lookDetail)
                            color: theme.text2; font.family: theme.body; font.pixelSize: 14
                        }

                        /* Every effect and scene, one click away */
                        EffectPicker {
                            id: picker
                            Layout.fillWidth: true
                            Layout.maximumWidth: 460
                            Layout.topMargin: Math.round(Math.max(14, Math.min(26, lightCard.height * 0.04)))
                        }

                        /* Colour */
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: Math.round(Math.max(16, Math.min(34, lightCard.height * 0.05)))
                            spacing: 10
                            Overline { text: "COLOUR"; Layout.preferredWidth: 96 }
                            Row {
                                id: swatchRow
                                Layout.fillWidth: true
                                spacing: 2
                                /* One row only: as many swatches as fit, then the + */
                                readonly property real dot: lightCard.height > 520 ? 30 : 26
                                readonly property int fit: Math.max(2, Math.floor((width + 2) / (dot + 8)) - 1)
                                Repeater {
                                    model: app.quickColors.slice(0, swatchRow.fit)
                                    ColorDot { swatch: modelData.color; size: swatchRow.dot }
                                }
                                /* Any other colour */
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 26; height: 26; radius: 13
                                    color: mc.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(1, 1, 1, 0.06)
                                    border.color: theme.line
                                    Icon { anchors.centerIn: parent; path: "M12 6v12M6 12h12"; size: 12; stroke: 2.2; color: theme.text }
                                    Clickable { name: "Any colour"; round: 14; id: mc; anchors.fill: parent; onClicked: root.openLighting("effects") }
                                    Tip { visible: mc.containsMouse; text: "Any colour"; delay: 400 }
                                }
                            }
                        }

                        /* Speed, for moving effects */
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 10
                            spacing: 10
                            opacity: app.usesSpeed ? 1 : 0.35
                            enabled: app.usesSpeed
                            Overline { text: "SPEED"; Layout.preferredWidth: 96 }
                            AccentSlider { Layout.fillWidth: true; Layout.maximumWidth: 380; value: app.speed; onMoved2: (v) => app.setSpeed(v) }
                            Text { text: app.usesSpeed ? app.speed + "%" : "—"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }; Layout.preferredWidth: 36 }
                            Item { Layout.fillWidth: true }
                        }

                        Item { Layout.fillHeight: true; Layout.minimumHeight: 14; Layout.preferredHeight: 14 }
                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }

                        /* Your devices, lit in the current colour */
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 14
                            spacing: 10
                            Overline {
                                Layout.preferredWidth: 96
                                text: root.scanShown ? "LOOKING" : (app.deviceCount === 1 ? "1 DEVICE" : app.deviceCount + " DEVICES")
                            }
                            Row {
                                id: devFlow
                                Layout.fillWidth: true
                                spacing: 8
                                readonly property int fit: Math.max(1, Math.floor((width + 8) / 44))
                                readonly property int shownCount: app.deviceCount <= fit ? app.deviceCount : fit - 1
                                Repeater {
                                    model: app.devices.slice(0, devFlow.shownCount)
                                    Rectangle {
                                        width: 36; height: 36; radius: 11
                                        color: dm.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.045)
                                        border.color: dm.containsMouse ? theme.lineHi : theme.line
                                        DeviceIcon {
                                            anchors.centerIn: parent
                                            kind: modelData.kind; size: 19
                                            color: theme.accent
                                        }
                                        Clickable { name: modelData.name; round: 10; id: dm; anchors.fill: parent; onClicked: app.openDevice(modelData.index) }
                                        Tip { visible: dm.containsMouse; text: modelData.name; delay: 300 }
                                    }
                                }
                                Rectangle {
                                    visible: app.deviceCount > devFlow.shownCount
                                    width: 36; height: 36; radius: 11
                                    color: mo.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.045)
                                    border.color: theme.line
                                    Text { anchors.centerIn: parent; text: "+" + (app.deviceCount - devFlow.shownCount); color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
                                    Clickable { name: "All devices"; round: 10; id: mo; anchors.fill: parent; onClicked: root.go("devices") }
                                }
                                Repeater {
                                    model: root.scanShown && app.deviceCount === 0 ? 5 : 0
                                    Shimmer { width: 36; height: 36; radius: 11 }
                                }
                            }
                            Text {
                                text: "Manage"
                                color: mg.containsMouse ? theme.text : theme.text2
                                font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                                Clickable { name: "Manage devices"; round: 8; id: mg; anchors.fill: parent; anchors.margins: -6; onClicked: root.go("devices") }
                            }
                        }
                    }
                }
            }

            /*-------------------------------------------*\
            | Cooling                                     |
            \*-------------------------------------------*/
            Card {
                id: fanCard
                Layout.preferredWidth: page.narrow ? -1 : page.side
                Layout.fillWidth: page.narrow
                Layout.fillHeight: !page.narrow
                Layout.preferredHeight: page.narrow ? 330 : -1

                readonly property var presets: [
                    { text: "Quiet", value: "quiet" }, { text: "Balanced", value: "balanced" },
                    { text: "Performance", value: "performance" }, { text: "Full speed", value: "full" },
                    { text: "Custom", value: "custom" }, { text: "BIOS (off)", value: "bios" }
                ]

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Overline { text: "COOLING"; Layout.fillWidth: true }
                        Dropdown {
                            implicitWidth: 148
                            model: fanCard.presets
                            currentIndex: {
                                if(!app.fansEnabled) return 5
                                for(var i = 0; i < fanCard.presets.length; i++) if(fanCard.presets[i].value === app.fanPreset) return i
                                return 1
                            }
                            onActivated: (i) => {
                                var v = fanCard.presets[i].value
                                if(v === "bios") { app.setFansEnabled(false); return }
                                if(!app.fansEnabled) app.setFansEnabled(true)
                                app.setFanPreset(v)
                            }
                        }
                    }

                    /* Speed right now */
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        SpinningFan { size: 44; rpm: page.avgRpm; color: app.fansEnabled ? theme.accent : theme.text2 }
                        ColumnLayout {
                            spacing: 0
                            RowLayout {
                                spacing: 6
                                Text {
                                    text: page.avgRpm > 0 ? page.avgRpm.toLocaleString(Qt.locale(), "f", 0) : "—"
                                    color: theme.text; font.family: theme.display; font.pixelSize: 30; font.weight: Font.Bold; font.features: { "tnum": 1 }
                                }
                                Text { Layout.alignment: Qt.AlignBottom; Layout.bottomMargin: 5; text: "RPM"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.5 }
                            }
                            Text {
                                text: !app.fansEnabled ? "On your motherboard's own curve"
                                    : (page.avgDuty >= 0 ? "Average of " + page.caseFans.length + " fans · " + page.avgDuty + "% speed" : "Average of your case fans")
                                color: theme.text2; font.family: theme.body; font.pixelSize: 12
                            }
                        }
                    }

                    /* The last few minutes: fan speed, with CPU temperature behind it */
                    Item {
                        id: chartBox
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 60

                        Text {
                            visible: app.fansProblem !== ""
                            anchors.fill: parent
                            wrapMode: Text.WordWrap
                            verticalAlignment: Text.AlignVCenter
                            text: app.fansProblem + ". " + app.fansProblemText
                            color: theme.text2; font.family: theme.body; font.pixelSize: 12
                        }

                        Canvas {
                            id: chart
                            visible: app.fansProblem === ""
                            anchors.fill: parent
                            property var rpm: root.rpmHistory
                            property var temp: root.tempHistory
                            property color tint: theme.accent
                            property real phase: theme.cycling ? theme.phase : 0
                            onRpmChanged: requestPaint(); onTintChanged: requestPaint(); onPhaseChanged: requestPaint(); onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                            onPaint: {
                                var c = getContext("2d"); c.reset()
                                var w = width, h = height
                                var n = rpm.length
                                if(n < 2) {
                                    c.strokeStyle = Qt.rgba(1, 1, 1, 0.05); c.lineWidth = 1
                                    for(var g0 = 1; g0 < 4; g0++) { c.beginPath(); c.moveTo(0, Math.round(h * g0 / 4) + 0.5); c.lineTo(w, Math.round(h * g0 / 4) + 0.5); c.stroke() }
                                    return
                                }
                                var max = 0
                                for(var i = 0; i < n; i++) max = Math.max(max, rpm[i])
                                max = Math.max(600, max * 1.25)
                                var step = (w - 4) / (n - 1)
                                var x0 = 0
                                c.save()
                                c.beginPath(); c.moveTo(x0, h)
                                for(i = 0; i < n; i++) c.lineTo(x0 + i * step, h - rpm[i] / max * h)
                                c.lineTo(x0 + (n - 1) * step, h); c.closePath(); c.clip()
                                /* The fill: the accent (or the scene's colours, flowing) fading downward */
                                c.fillStyle = theme.wash(c, w, 0.30); c.fillRect(0, 0, w, h)
                                var fade = c.createLinearGradient(0, 0, 0, h)
                                fade.addColorStop(0, Qt.rgba(0, 0, 0, 0)); fade.addColorStop(1, Qt.rgba(0, 0, 0, 1))
                                c.globalCompositeOperation = "destination-out"; c.fillStyle = fade; c.fillRect(0, 0, w, h)
                                c.restore()
                                c.strokeStyle = Qt.rgba(1, 1, 1, 0.05); c.lineWidth = 1
                                for(var g = 1; g < 4; g++) { c.beginPath(); c.moveTo(0, Math.round(h * g / 4) + 0.5); c.lineTo(w, Math.round(h * g / 4) + 0.5); c.stroke() }
                                /* CPU temperature, faint, on a 20-100 C scale */
                                c.beginPath()
                                var started = false
                                for(i = 0; i < temp.length; i++) {
                                    if(!(temp[i] > 0)) continue
                                    var ty = h - (Math.min(100, Math.max(20, temp[i])) - 20) / 80 * h
                                    if(!started) { c.moveTo(x0 + i * step, ty); started = true } else c.lineTo(x0 + i * step, ty)
                                }
                                c.strokeStyle = Qt.rgba(1, 1, 1, 0.22); c.lineWidth = 1.5; c.stroke()
                                /* Fan speed */
                                c.beginPath()
                                for(i = 0; i < n; i++) { var y = h - rpm[i] / max * h; if(i === 0) c.moveTo(x0, y); else c.lineTo(x0 + i * step, y) }
                                c.strokeStyle = theme.wash(c, w, 1); c.lineWidth = 2; c.stroke()
                                var lx = x0 + (n - 1) * step, ly = h - rpm[n - 1] / max * h
                                c.fillStyle = theme.cycling ? theme.flowAt(0.45, 0.3) : Qt.rgba(tint.r, tint.g, tint.b, 0.3); c.beginPath(); c.arc(lx - 3, ly, 7, 0, Math.PI * 2); c.fill()
                                c.fillStyle = "#FFFFFF"; c.beginPath(); c.arc(lx - 3, ly, 3, 0, Math.PI * 2); c.fill()
                            }
                        }
                        Text {
                            visible: app.fansProblem === "" && root.rpmHistory.length < 2
                            anchors.centerIn: parent
                            text: "Gathering fan speeds…"
                            color: theme.muted; font.family: theme.body; font.pixelSize: 12
                        }
                    }

                    /* Temperatures */
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: [
                                { k: "CPU", t: app.cpuTemp },
                                { k: "GPU", t: app.gpuTemp }
                            ]
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 44; radius: 14
                                color: Qt.rgba(1, 1, 1, 0.04); border.color: theme.line
                                RowLayout {
                                    anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                                    Rectangle { width: 7; height: 7; radius: 3.5; color: modelData.t > 0 ? theme.tempColor(modelData.t) : theme.muted }
                                    Text { text: modelData.k; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium; Layout.fillWidth: true }
                                    Text { text: modelData.t > 0 ? Math.round(modelData.t) + "°C" : "—"; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.Bold; font.features: { "tnum": 1 } }
                                }
                            }
                        }
                        Rectangle {
                            implicitHeight: 44; implicitWidth: 44; radius: 14
                            color: fo.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.04)
                            border.color: fo.containsMouse ? theme.lineHi : theme.line
                            Icon { anchors.centerIn: parent; path: "M9 6l6 6-6 6"; size: 15; stroke: 2.2; color: theme.text }
                            Clickable { name: "Cooling"; round: 12; id: fo; anchors.fill: parent; onClicked: root.go("fans") }
                            Tip { visible: fo.containsMouse; text: "Cooling"; delay: 300 }
                        }
                    }
                }
            }
        }

        /*===============================================*\
        | Row 2: looks, in one line                       |
        \*===============================================*/
        Card {
            Layout.fillWidth: true
            Layout.preferredHeight: 132
            Layout.maximumHeight: 132

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 22; anchors.rightMargin: 22; anchors.topMargin: 16; anchors.bottomMargin: 18
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    Overline { text: "LOOKS"; Layout.fillWidth: true }
                    Text {
                        text: "All looks"
                        color: al.containsMouse ? theme.text : theme.text2
                        font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                        Clickable { name: "All looks"; round: 8; id: al; anchors.fill: parent; anchors.margins: -6; onClicked: root.openLighting("looks") }
                    }
                }

                RowLayout {
                    id: lookRow
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10
                    /* Yours first, then the ready-made ones: as many as fit, and Save */
                    readonly property var all: app.profiles.map(function(p) { return { name: p.name, active: p.active, saved: true } })
                                               .concat(app.quickLooks.map(function(l, i) { return { name: l.name, effect: l.effect, color: l.color, index: i, active: false, saved: false } }))
                    readonly property int fit: Math.max(2, Math.floor((width + spacing) / 176))
                    Repeater {
                        model: lookRow.all.slice(0, lookRow.fit - 1)
                        Rectangle {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            Layout.preferredWidth: 1
                            radius: 16
                            color: modelData.active ? theme.tint(0.1) : (lm.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.035))
                            border.color: modelData.active ? theme.tint(0.4) : (lm.containsMouse ? theme.lineHi : theme.line)
                            Behavior on color { ColorAnimation { duration: 120 } }
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 12
                                spacing: 11
                                EffectLogo {
                                    visible: !modelData.saved
                                    Layout.preferredWidth: 36; Layout.preferredHeight: 36
                                    effect: modelData.saved ? 0 : modelData.effect; color: modelData.saved ? theme.accent : modelData.color
                                    animate: lm.containsMouse
                                }
                                Rectangle {
                                    visible: modelData.saved
                                    Layout.preferredWidth: 36; Layout.preferredHeight: 36; radius: 10
                                    color: theme.tint(0.12); border.color: theme.tint(0.22)
                                    Icon { anchors.centerIn: parent; path: icons.looks; size: 18; color: theme.accent }
                                }
                                Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideRight }
                            }
                            Clickable { id: lm; name: modelData.name; round: 16; anchors.fill: parent; onClicked: modelData.saved ? app.applyProfile(modelData.name) : app.applyQuickLook(modelData.index) }
                        }
                    }
                    Btn { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; radius: 16; text: "Save look"; icon: icons.save; onClicked: root.openLighting("looks") }
                }
            }
        }
    }
    }
}
