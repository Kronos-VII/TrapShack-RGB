import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Home: what's playing in big type, every effect in a scrolling row,
   and your setup at a glance */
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
    property string filter: "all"
    property int hovered: -1
    readonly property var shown: app.effects.filter(function(e) {
        return filter === "all" || (filter === "scenes" ? e.scene : !e.scene)
    })

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 56; anchors.rightMargin: 56; anchors.topMargin: 18; anchors.bottomMargin: 8
        spacing: 32

        /*-----------------------------------------------*\
        | Left: status, the headline, the effects row      |
        \*-----------------------------------------------*/
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            spacing: 0

            Flow {
                Layout.fillWidth: true
                spacing: 8
                StatusChip { dot: true; text: root.scanShown ? "Scanning for devices…" : app.deviceCount + (app.deviceCount === 1 ? " device" : " devices") + " in sync" }
                StatusChip { visible: app.cpuTemp > 0; text: "CPU " + Math.round(app.cpuTemp) + "°"; tone: app.cpuTemp >= 65 ? theme.tempColor(app.cpuTemp) : theme.text }
                StatusChip { visible: app.gpuTemp > 0; text: "GPU " + Math.round(app.gpuTemp) + "°"; tone: app.gpuTemp >= 65 ? theme.tempColor(app.gpuTemp) : theme.text }
                StatusChip { visible: page.avgRpm > 0; text: page.avgRpm.toLocaleString(Qt.locale(), "f", 0) + " RPM"; fanRpm: page.avgRpm; onClicked: root.go("fans") }
            }

            Item { Layout.fillHeight: true; Layout.minimumHeight: 24 }

            RowLayout {
                Layout.fillWidth: true
                spacing: 28
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 0
                    Overline { text: "NOW PLAYING" }

                    /* The look, big: the effect in white, the colour in its own colour */
                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        textFormat: Text.StyledText
                        text: page.parts.length > 1
                              ? page.parts[0] + " <font color='" + app.color + "'>" + page.parts.slice(1).join(" ") + "</font>"
                              : app.lookTitle
                        color: theme.text
                        font.family: theme.display; font.pixelSize: Math.min(92, Math.max(56, page.width / 16)); font.weight: Font.ExtraBold
                        font.letterSpacing: -2.5
                        elide: Text.ElideRight
                        maximumLineCount: 1
                        opacity: app.isOn ? 1 : 0.45
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 14
                        Layout.maximumWidth: 520
                        wrapMode: Text.WordWrap
                        text: !app.isOn ? "Lights are off. Press the power button to bring them back."
                              : (page.current ? page.current.description : app.lookDetail)
                        color: theme.text2; font.family: theme.body; font.pixelSize: 15; lineHeight: 1.3
                    }
                    RowLayout {
                        Layout.topMargin: 22
                        spacing: 10
                        Btn { text: "Change colour"; icon: icons.colour; variant: "primary"; onClicked: root.go("colour") }
                        Btn { text: "Save this look"; icon: icons.save; onClicked: root.go("looks") }
                    }
                }
                /* The look itself, big, inside its brightness dial */
                ColumnLayout {
                    visible: page.width > 1100
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 10
                    OrbDial {
                        id: dial
                        previewEffect: page.hovered
                        Layout.alignment: Qt.AlignHCenter
                        /* The light itself, softly lighting the page behind the orb */
                        DriftGlow {
                            z: -1
                            visible: !app.softwareRendering
                            size: dial.size * 2.4
                            tint: app.color
                            strength: app.isOn ? 0.10 : 0
                            fromX: (dial.width - size) / 2; toX: fromX
                            fromY: (dial.height - size) / 2; toY: fromY
                            duration: 60000
                            Behavior on strength { NumberAnimation { duration: 300 } }
                        }
                        size: Math.min(280, Math.max(220, page.height * 0.36))
                    }
                    RowLayout {
                        Layout.preferredWidth: dial.size
                        Layout.alignment: Qt.AlignHCenter
                        opacity: app.usesSpeed ? 1 : 0
                        enabled: app.usesSpeed
                        spacing: 10
                        Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                        AccentSlider { Layout.fillWidth: true; value: app.speed; onMoved2: (v) => app.setSpeed(v) }
                        Text { text: app.speed + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }; Layout.preferredWidth: 34 }
                    }
                }
            }

            Item { Layout.fillHeight: true; Layout.minimumHeight: 24 }

            /* Effects: one clean scrolling row, as many as there are */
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
                RoundIcon { tip: "Back"; icon: "M15 6l-6 6 6 6"; enabled: strip.contentX > 1; onClicked: strip.slide(-1) }
                RoundIcon { tip: "More effects"; icon: "M9 6l6 6-6 6"; enabled: strip.contentX < strip.contentWidth - strip.width - 1; onClicked: strip.slide(1) }
            }

            Item {
                Layout.fillWidth: true
                Layout.topMargin: 16
                Layout.preferredHeight: 122

                ListView {
                    id: strip
                    anchors.fill: parent
                    orientation: ListView.Horizontal
                    spacing: 18
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: page.shown
                    cacheBuffer: 400

                    function slide(dir) {
                        slideAnim.to = Math.max(0, Math.min(contentWidth - width, contentX + dir * width * 0.8))
                        slideAnim.restart()
                    }
                    NumberAnimation { id: slideAnim; target: strip; property: "contentX"; duration: 420; easing.type: Easing.OutCubic }

                    /* The mouse wheel scrolls the row sideways */
                    WheelHandler {
                        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                        onWheel: (e) => {
                            var d = (e.angleDelta.y !== 0 ? e.angleDelta.y : e.angleDelta.x)
                            strip.contentX = Math.max(0, Math.min(strip.contentWidth - strip.width, strip.contentX - d))
                        }
                    }

                    ScrollBar.horizontal: ScrollBar {
                        policy: strip.contentWidth > strip.width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                        height: 4
                        contentItem: Rectangle { implicitHeight: 4; radius: 2; color: Qt.rgba(1, 1, 1, 0.16) }
                    }

                    delegate: Item {
                        id: orb
                        width: 86; height: 122
                        readonly property bool active: app.effect === modelData.id
                        readonly property bool hot: om.containsMouse
                        onHotChanged: if(hot) page.hovered = modelData.id; else if(page.hovered === modelData.id) page.hovered = -1
                        Component.onDestruction: if(page.hovered === modelData.id) page.hovered = -1

                        /* Ring around the effect that's playing */
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 0
                            width: 82; height: 82; radius: 41
                            color: "transparent"
                            border.color: orb.active ? Qt.rgba(1, 1, 1, 0.85) : (orb.hot ? theme.lineHi : "transparent")
                            border.width: 1.5
                            Behavior on border.color { ColorAnimation { duration: 160 } }
                        }
                        EffectFrame {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 1
                            width: 80; height: 80; radius: 40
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

                /* Soft fades at the edges when there's more to scroll to */
                Rectangle {
                    visible: strip.contentX > 1
                    anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                    width: 60
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: "#08080B" }
                        GradientStop { position: 1; color: Qt.rgba(0.03, 0.03, 0.043, 0) }
                    }
                }
                Rectangle {
                    visible: strip.contentX < strip.contentWidth - strip.width - 1
                    anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                    width: 60
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: Qt.rgba(0.03, 0.03, 0.043, 0) }
                        GradientStop { position: 1; color: "#08080B" }
                    }
                }
            }
        }

        /*-----------------------------------------------*\
        | Right: your setup                               |
        \*-----------------------------------------------*/
        Rectangle {
            Layout.preferredWidth: Math.min(440, page.width * 0.36)
            Layout.fillHeight: true
            radius: 28
            gradient: Gradient {
                GradientStop { position: 0.0; color: theme.cardHi }
                GradientStop { position: 1.0; color: theme.card }
            }
            border.color: Qt.rgba(1, 1, 1, 0.08)
            GlassSheen { strength: 0.8 }

            ColumnLayout {
                id: setupCol
                anchors.fill: parent
                anchors.margins: 12
                anchors.topMargin: 20
                spacing: 4

                RowLayout {
                    Layout.leftMargin: 12; Layout.rightMargin: 10; Layout.bottomMargin: 8
                    Text { text: "Your setup"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold; Layout.fillWidth: true }
                    Text {
                        text: "Manage"
                        color: mm.containsMouse ? theme.text : theme.text2
                        font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                        MouseArea { id: mm; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("devices") }
                    }
                }

                ListView {
                    id: setupList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredHeight: contentHeight
                    Layout.maximumHeight: contentHeight
                    clip: true
                    spacing: 2
                    boundsBehavior: Flickable.StopAtBounds
                    model: app.devices
                    ScrollBar.vertical: ScrollBar {
                        policy: setupList.contentHeight > setupList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                        contentItem: Rectangle { implicitWidth: 4; radius: 2; color: Qt.rgba(1, 1, 1, 0.16) }
                    }

                    delegate: Rectangle {
                        width: setupList.width
                        height: 62
                        radius: 16
                        color: dm.containsMouse ? Qt.rgba(1, 1, 1, 0.045) : "transparent"
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12; anchors.rightMargin: 14
                            spacing: 14
                            Rectangle {
                                width: 40; height: 40; radius: 12
                                color: Qt.rgba(1, 1, 1, 0.05)
                                border.color: Qt.rgba(1, 1, 1, 0.05)
                                DeviceIcon { anchors.centerIn: parent; kind: modelData.kind; size: 21; color: Qt.lighter(theme.soft, 1.3) }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                Text { Layout.fillWidth: true; text: modelData.type; color: theme.muted; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
                            }
                            /* Its lights, as they are now */
                            EffectPreview {
                                Layout.preferredWidth: 72; Layout.preferredHeight: 6
                                radius: 3
                                effect: app.effect; color: app.color; brightness: app.isOn ? Math.max(30, app.brightness) : 0; speed: app.speed
                                animate: false
                            }
                            Text {
                                Layout.preferredWidth: 30
                                horizontalAlignment: Text.AlignRight
                                text: modelData.leds > 0 ? modelData.leds : ""
                                color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.features: { "tnum": 1 }
                            }
                        }
                        MouseArea { id: dm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.openDevice(modelData.index) }
                    }
                }

                /* Still looking, nothing yet: placeholder rows */
                Repeater {
                    model: root.scanShown && app.deviceCount === 0 ? 4 : 0
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 12; Layout.rightMargin: 14
                        Layout.preferredHeight: 62
                        spacing: 14
                        opacity: 1 - index * 0.18
                        Shimmer { width: 40; height: 40; radius: 12 }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            Shimmer { Layout.preferredWidth: 150 - index * 12; height: 11; radius: 5 }
                            Shimmer { Layout.preferredWidth: 80; height: 9; radius: 4 }
                        }
                    }
                }
                Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }

                /* Quick looks: one tap, every device */
                Rectangle { Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.topMargin: 6; height: 1; color: theme.line }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.topMargin: 14
                    Overline { text: "QUICK LOOKS"; Layout.fillWidth: true }
                    Text {
                        text: "All looks"
                        color: lk.containsMouse ? theme.text : theme.text2
                        font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                        MouseArea { id: lk; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("looks") }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 6; Layout.rightMargin: 6; Layout.topMargin: 10; Layout.bottomMargin: 6
                    spacing: 0
                    Repeater {
                        model: Math.min(5, app.quickLooks.length)
                        Item {
                            readonly property var look: app.quickLooks[index]
                            Layout.fillWidth: true
                            implicitHeight: 84
                            EffectFrame {
                                id: qf
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 2
                                width: 52; height: 52; radius: 26
                                effect: look.effect; color: look.color; brightness: look.brightness; speed: look.speed
                                animate: ql.containsMouse
                                glow: ql.containsMouse
                                scale: ql.containsMouse ? 1.08 : 1
                                Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.top: qf.bottom; anchors.topMargin: 8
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
                }

                Text {
                    visible: app.deviceCount === 0 && !root.scanShown
                    Layout.margins: 12
                    text: root.scanShown ? "Looking for your RGB hardware…" : "No devices found yet. Close other RGB apps, then press Rescan on Devices."
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                }
            }
        }
    }
}
