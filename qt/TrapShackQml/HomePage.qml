import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Home: one glance, one click. Four cards on one grid, nothing else.
     Lighting (what's playing, brightness, colour, speed, devices) | Fans
     Effects (every effect, as orbs)                               | Quick looks
   The cards fill the window at any size, so there is no empty space */
Item {
    id: page

    readonly property var parts: app.lookTitle.split(" · ")
    readonly property var current: {
        for(var i = 0; i < app.effects.length; i++) if(app.effects[i].id === app.effect) return app.effects[i]
        return null
    }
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
    property string filter: "all"
    property int hovered: -1
    readonly property bool previewing: hovered >= 0 && hovered !== app.effect
    readonly property var shown: app.effects.filter(function(e) {
        return filter === "all" || (filter === "scenes" ? e.scene : !e.scene)
    })

    /* The right column is a third of the width, on both rows, so the two
       rows line up exactly */
    readonly property real side: Math.max(330, Math.round((width - 112 - 18) / 3))

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 56; anchors.rightMargin: 56; anchors.topMargin: 14; anchors.bottomMargin: 6
        spacing: 18

        /*===============================================*\
        | Row 1: Lighting | Fans                          |
        \*===============================================*/
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            /*-------------------------------------------*\
            | Lighting                                    |
            \*-------------------------------------------*/
            Card {
                id: lightCard
                Layout.fillWidth: true
                Layout.fillHeight: true
                /* The PC is 1.2 times taller than wide */
                readonly property real pcHeight: Math.max(200, Math.min(480, height - 60, width * 0.36 * 1.2))

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 26
                    spacing: 34

                    /* Your PC, lit by your lighting */
                    Item {
                        Layout.preferredWidth: lightCard.pcHeight / 1.2
                        Layout.fillHeight: true
                        DriftGlow {
                            visible: !app.softwareRendering
                            anchors.centerIn: pcView
                            size: lightCard.pcHeight * 1.7
                            tint: app.color
                            strength: app.isOn ? 0.10 : 0
                            fromX: (parent.width - size) / 2; toX: fromX
                            fromY: (parent.height - size) / 2; toY: fromY
                            Behavior on strength { NumberAnimation { duration: 300 } }
                        }
                        PcPreview {
                            id: pcView
                            anchors.centerIn: parent
                            height: lightCard.pcHeight
                            width: height / 1.2
                            effect: page.previewing ? page.hovered : app.effect
                            brightness: page.previewing ? 100 : (app.isOn ? Math.max(25, app.brightness) : 0)
                            speed: page.previewing ? 50 : app.speed
                            fanRpm: page.avgRpm
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 0

                        Item { Layout.fillHeight: true; Layout.minimumHeight: 14; Layout.preferredHeight: 14 }
                        Overline { text: page.previewing ? "PREVIEW" : "NOW PLAYING"; color: page.previewing ? theme.accent : theme.muted }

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
                            font.pixelSize: Math.round(Math.max(36, Math.min(60, lightCard.height * 0.12)))
                            font.weight: Font.ExtraBold
                            font.letterSpacing: -1.5
                            elide: Text.ElideRight
                            maximumLineCount: 1
                            opacity: app.isOn ? 1 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 200 } }
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 8
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: !app.isOn ? "Lights are off. Press the power button below to bring them back."
                                  : (page.current ? page.current.description : app.lookDetail)
                            color: theme.text2; font.family: theme.body; font.pixelSize: 14; lineHeight: 1.25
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
                                    MouseArea { id: mc; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("colour") }
                                    ToolTip.visible: mc.containsMouse; ToolTip.text: "Any colour"; ToolTip.delay: 400
                                }
                            }
                        }

                        /* Brightness */
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 14
                            spacing: 10
                            Overline { text: "BRIGHTNESS"; Layout.preferredWidth: 96 }
                            AccentSlider { Layout.fillWidth: true; Layout.maximumWidth: 380; value: app.brightness; enabled: app.isOn; onMoved2: (v) => app.setBrightness(v) }
                            Text { text: app.brightness + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }; Layout.preferredWidth: 36 }
                            Item { Layout.fillWidth: true }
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
                                            color: app.isOn ? Qt.lighter(app.color, 1.15) : theme.muted
                                        }
                                        MouseArea { id: dm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.openDevice(modelData.index) }
                                        ToolTip.visible: dm.containsMouse; ToolTip.text: modelData.name; ToolTip.delay: 300
                                    }
                                }
                                Rectangle {
                                    visible: app.deviceCount > devFlow.shownCount
                                    width: 36; height: 36; radius: 11
                                    color: mo.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.045)
                                    border.color: theme.line
                                    Text { anchors.centerIn: parent; text: "+" + (app.deviceCount - devFlow.shownCount); color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
                                    MouseArea { id: mo; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("devices") }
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
                                MouseArea { id: mg; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("devices") }
                            }
                        }
                    }
                }
            }

            /*-------------------------------------------*\
            | Fans                                        |
            \*-------------------------------------------*/
            Card {
                id: fanCard
                Layout.preferredWidth: page.side
                Layout.fillHeight: true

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
                        Overline { text: "FANS"; Layout.fillWidth: true }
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
                            onRpmChanged: requestPaint(); onTintChanged: requestPaint(); onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                            onPaint: {
                                var c = getContext("2d"); c.reset()
                                var w = width, h = height
                                c.strokeStyle = Qt.rgba(1, 1, 1, 0.05); c.lineWidth = 1
                                for(var g = 1; g < 4; g++) { c.beginPath(); c.moveTo(0, Math.round(h * g / 4) + 0.5); c.lineTo(w, Math.round(h * g / 4) + 0.5); c.stroke() }
                                var n = rpm.length
                                if(n < 2) return
                                var max = 0
                                for(var i = 0; i < n; i++) max = Math.max(max, rpm[i])
                                max = Math.max(600, max * 1.25)
                                var step = (w - 4) / (n - 1)
                                var x0 = 0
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
                                var grad = c.createLinearGradient(0, 0, 0, h)
                                grad.addColorStop(0, Qt.rgba(tint.r, tint.g, tint.b, 0.28)); grad.addColorStop(1, Qt.rgba(tint.r, tint.g, tint.b, 0))
                                c.beginPath(); c.moveTo(x0, h)
                                for(i = 0; i < n; i++) c.lineTo(x0 + i * step, h - rpm[i] / max * h)
                                c.lineTo(x0 + (n - 1) * step, h); c.closePath(); c.fillStyle = grad; c.fill()
                                c.beginPath()
                                for(i = 0; i < n; i++) { var y = h - rpm[i] / max * h; if(i === 0) c.moveTo(x0, y); else c.lineTo(x0 + i * step, y) }
                                c.strokeStyle = tint; c.lineWidth = 2; c.stroke()
                                var lx = x0 + (n - 1) * step, ly = h - rpm[n - 1] / max * h
                                c.fillStyle = Qt.rgba(tint.r, tint.g, tint.b, 0.3); c.beginPath(); c.arc(lx - 3, ly, 7, 0, Math.PI * 2); c.fill()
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
                            MouseArea { id: fo; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("fans") }
                            ToolTip.visible: fo.containsMouse; ToolTip.text: "Fan Control"; ToolTip.delay: 300
                        }
                    }
                }
            }
        }

        /*===============================================*\
        | Row 2: Effects | Quick looks                    |
        \*===============================================*/
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 196
            Layout.maximumHeight: 196
            spacing: 18

            /*-------------------------------------------*\
            | Effects: every effect as an orb, a page at  |
            | a time; nothing is ever cut off             |
            \*-------------------------------------------*/
            Card {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22; anchors.rightMargin: 22; anchors.topMargin: 16; anchors.bottomMargin: 10
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        Overline { text: "EFFECTS" }
                        Repeater {
                            model: [{ t: "All", v: "all" }, { t: "Colour", v: "colour" }, { t: "Scenes", v: "scenes" }]
                            Text {
                                text: modelData.t
                                color: page.filter === modelData.v ? theme.text : (fm.containsMouse ? theme.text2 : theme.muted)
                                font.family: theme.body; font.pixelSize: 13; font.weight: page.filter === modelData.v ? Font.DemiBold : Font.Medium
                                MouseArea { id: fm; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { page.filter = modelData.v; page.hovered = -1; strip.contentX = 0 } }
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Text { text: page.shown.length + " effects"; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                        RoundIcon { tip: "Back"; icon: "M15 6l-6 6 6 6"; enabled: strip.contentX > 1; opacity: enabled ? 1 : 0.35; onClicked: strip.slide(-1) }
                        RoundIcon { tip: "More effects"; icon: "M9 6l6 6-6 6"; enabled: strip.contentX < strip.contentWidth - strip.width - 1; opacity: enabled ? 1 : 0.35; onClicked: strip.slide(1) }
                    }

                    ListView {
                        id: strip
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        orientation: ListView.Horizontal
                        clip: true
                        interactive: false
                        model: page.shown
                        cacheBuffer: 400

                        /* As many whole orbs as fit, spread evenly; paging moves by a
                           whole page so an orb is never cut in half */
                        readonly property int cell: 86
                        readonly property int perPage: Math.max(1, Math.floor((width + 12) / (cell + 12)))
                        spacing: (count > perPage && perPage > 1) ? (width - perPage * cell) / (perPage - 1) : 16
                        readonly property real pageWidth: perPage * (cell + spacing)

                        function slide(dir) {
                            var last = Math.max(0, contentWidth - width)
                            var target = Math.round((contentX + dir * pageWidth) / (cell + spacing)) * (cell + spacing)
                            slideAnim.to = Math.max(0, Math.min(last, target))
                            slideAnim.restart()
                        }
                        NumberAnimation { id: slideAnim; target: strip; property: "contentX"; duration: 420; easing.type: Easing.OutCubic }

                        WheelHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                            onWheel: (e) => { var d = (e.angleDelta.y !== 0 ? e.angleDelta.y : e.angleDelta.x); if(!slideAnim.running) strip.slide(d > 0 ? -1 : 1) }
                        }

                        delegate: Item {
                            id: orb
                            width: strip.cell; height: 122
                            readonly property bool active: app.effect === modelData.id
                            readonly property bool hot: om.containsMouse
                            onHotChanged: if(hot) page.hovered = modelData.id; else if(page.hovered === modelData.id) page.hovered = -1
                            Component.onDestruction: if(page.hovered === modelData.id) page.hovered = -1

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 2
                                width: 80; height: 80; radius: 40
                                color: "transparent"
                                border.color: orb.active ? Qt.rgba(1, 1, 1, 0.85) : (orb.hot ? theme.lineHi : "transparent")
                                border.width: 1.5
                                Behavior on border.color { ColorAnimation { duration: 160 } }
                            }
                            EffectFrame {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 5
                                width: 74; height: 74; radius: 37
                                effect: modelData.id
                                color: app.usesColor ? app.color : theme.accent
                                brightness: 100; speed: 50
                                glow: true
                                animate: orb.active || orb.hot
                                scale: orb.hot ? 1.05 : 1
                                Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 92
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData.name
                                elide: Text.ElideRight
                                color: orb.active || orb.hot ? theme.text : theme.text2
                                font.family: theme.body; font.pixelSize: 12; font.weight: orb.active ? Font.DemiBold : Font.Medium
                            }
                            MouseArea { id: om; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyEffect(modelData.id) }
                        }
                    }
                }
            }

            /*-------------------------------------------*\
            | Quick looks                                 |
            \*-------------------------------------------*/
            Card {
                id: lookCard
                Layout.preferredWidth: page.side
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22; anchors.rightMargin: 22; anchors.topMargin: 16; anchors.bottomMargin: 10
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Overline { text: "QUICK LOOKS"; Layout.fillWidth: true }
                        Text {
                            text: "All looks"
                            color: al.containsMouse ? theme.text : theme.text2
                            font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                            MouseArea { id: al; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("looks") }
                        }
                    }

                    RowLayout {
                        id: lookRow
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 0
                        readonly property int fit: Math.max(2, Math.min(5, Math.floor(width / 72)))
                        Repeater {
                            model: Math.min(lookRow.fit - 1, app.quickLooks.length)
                            Item {
                                readonly property var look: app.quickLooks[index]
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                EffectFrame {
                                    id: qf
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: 10
                                    width: 58; height: 58; radius: 29
                                    effect: look.effect; color: look.color; brightness: look.brightness; speed: look.speed
                                    animate: ql.containsMouse
                                    glow: true
                                    scale: ql.containsMouse ? 1.07 : 1
                                    Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.top: qf.bottom; anchors.topMargin: 14
                                    width: parent.width - 4
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    text: look.name
                                    color: ql.containsMouse ? theme.text : theme.text2
                                    font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                                }
                                MouseArea { id: ql; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyQuickLook(index) }
                            }
                        }
                        /* Save what's playing as a look */
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Rectangle {
                                id: saveOrb
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 10
                                width: 58; height: 58; radius: 29
                                color: sv.containsMouse ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.04)
                                border.color: sv.containsMouse ? theme.lineHi : theme.line
                                Icon { anchors.centerIn: parent; path: icons.save; size: 20; color: theme.text2 }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.top: saveOrb.bottom; anchors.topMargin: 14
                                text: "Save"
                                color: sv.containsMouse ? theme.text : theme.text2
                                font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                            }
                            MouseArea { id: sv; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("looks") }
                        }
                    }
                }
            }
        }
    }
}
