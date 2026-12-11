import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* One device: its lights live in their real layout, and its own
   effect, colour, brightness and speed */
ScrollPage {
    id: page
    readonly property var d: app.device
    property var leds: []
    property bool painting: false
    property color brush: app.color
    /* Paint a few lights at once; the view answers with the live colours */
    function paint(list) { app.paintLeds(list, brush); var copy = leds.slice(); for(var i = 0; i < list.length; i++) copy[list[i]] = brush.toString(); leds = copy }
    function range(start, count) { var out = []; for(var i = 0; i < count; i++) out.push(start + i); return out }
    /* Few lights: show one big glow of what it's showing instead of a sparse strip */
    readonly property bool few: (d.leds || 0) > 0 && (d.leds || 0) <= 16
    readonly property color average: {
        var n = leds.length, r = 0, g = 0, b = 0
        if(n === 0) return "#000000"
        for(var i = 0; i < n; i++) { var c = Qt.color(leds[i]); r += c.r; g += c.g; b += c.b }
        return Qt.rgba(r / n, g / n, b / n, 1)
    }

    Timer {
        interval: 100; repeat: true; triggeredOnStart: true
        running: Qt.application.state === Qt.ApplicationActive
        onTriggered: page.leds = app.deviceLeds()
    }

    /* Back and actions */
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Rectangle {
            implicitHeight: 34; implicitWidth: backRow.implicitWidth + 24; radius: 17
            color: bm.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.04)
            border.color: theme.line
            RowLayout {
                id: backRow; anchors.centerIn: parent; spacing: 6
                Icon { path: "M15 6l-6 6 6 6"; size: 14; stroke: 2.2; color: theme.text }
                Text { text: "All devices"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
            }
            Clickable { name: "Back to devices"; round: 10; id: bm; anchors.fill: parent; onClicked: root.go("devices") }
        }
        Item { Layout.fillWidth: true }
        Btn { text: "Rename"; variant: "ghost"; onClicked: { renameField.text = page.d.name || ""; renameSheet.open(); renameField.forceActiveFocus(); renameField.selectAll() } }
        Btn { text: "Device info"; variant: "ghost"; onClicked: infoSheet.open() }
        Btn { text: "Advanced"; icon: icons.settings; onClicked: app.deviceAdvanced() }
    }

    /* Who it is */
    RowLayout {
        Layout.fillWidth: true
        spacing: 20
        Rectangle {
            width: 76; height: 76; radius: 22
            gradient: Gradient {
                GradientStop { position: 0; color: theme.tint(0.20) }
                GradientStop { position: 1; color: theme.tint(0.05) }
            }
            border.color: theme.tint(0.28)
            DeviceIcon { anchors.centerIn: parent; kind: page.d.kind || "other"; size: 38; color: Qt.lighter(theme.soft, 1.3) }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            Text { Layout.fillWidth: true; text: page.d.name || ""; color: theme.text; font.family: theme.display; font.pixelSize: 34; font.weight: Font.Bold; elide: Text.ElideRight }
            Row {
                spacing: 8
                Chip { text: page.d.type || "" }
                Chip { visible: (page.d.vendor || "") !== ""; text: page.d.vendor || "" }
                Chip { text: (page.d.leds || 0) + " LEDs" }
                Rectangle {
                    visible: page.d.followsLook === false
                    height: ownRow.implicitHeight + 8; width: ownRow.implicitWidth + 20; radius: height / 2
                    color: theme.tint(0.10); border.color: theme.tint(0.30)
                    RowLayout {
                        id: ownRow
                        anchors.centerIn: parent
                        spacing: 8
                        Text { text: "Own colours"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
                        Text {
                            text: "Follow main look"
                            color: fl.containsMouse ? theme.text : theme.accent
                            font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold
                            Clickable { name: "Follow the main look"; round: 8; id: fl; anchors.fill: parent; anchors.margins: -4; onClicked: { page.painting = false; app.followMainLook() } }
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 16

        /*-------------------------------------------*\
        | Live: every zone in its real shape          |
        \*-------------------------------------------*/
        Card {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            implicitHeight: liveCol.implicitHeight + 44
            ColumnLayout {
                id: liveCol
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 22
                spacing: 18
                RowLayout {
                    Layout.fillWidth: true
                    Overline { text: page.painting ? "PAINT" : "LIVE"; Layout.fillWidth: true }
                    Rectangle { width: 7; height: 7; radius: 3.5; color: theme.accent
                        SequentialAnimation on opacity { loops: Animation.Infinite; running: root.inFront
                            NumberAnimation { to: 0.3; duration: 900 } NumberAnimation { to: 1; duration: 900 } } }
                    Text { visible: !page.painting; text: "What it's showing now"; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                    Segmented {
                        visible: page.d.canPaint === true
                        Layout.leftMargin: 10
                        options: [{ text: "Watch", value: false }, { text: "Paint", value: true }]
                        current: page.painting
                        onPicked: (v) => page.painting = v
                    }
                }
                /* Brush */
                RowLayout {
                    visible: page.painting
                    Layout.fillWidth: true
                    spacing: 8
                    Text { text: "Drag across lights to colour them."; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.fillWidth: true }
                    Repeater {
                        model: ["#FF1A1A", "#FF7A00", "#FFD000", "#22DD55", "#00D5FF", "#2B6BFF", "#9B4DFF", "#FF3DB4", "#FFFFFF"]
                        Rectangle {
                            width: 24; height: 24; radius: 12
                            color: modelData
                            border.width: Qt.colorEqual(page.brush, modelData) ? 2 : 1
                            border.color: Qt.colorEqual(page.brush, modelData) ? "#FFFFFF" : Qt.rgba(1, 1, 1, 0.14)
                            Clickable { name: "Paint with " + modelData; round: 12; anchors.fill: parent; anchors.margins: -2; onClicked: page.brush = modelData }
                        }
                    }
                    Rectangle {
                        width: 24; height: 24; radius: 12; color: "#0C0C11"; border.color: Qt.rgba(1, 1, 1, 0.2)
                        Icon { anchors.centerIn: parent; path: icons.power; size: 12; color: theme.text2 }
                        Clickable { name: "Paint lights off"; round: 12; anchors.fill: parent; onClicked: page.brush = "#000000" }
                        ToolTip.visible: offTip.containsMouse; ToolTip.text: "Off (paint lights dark)"; ToolTip.delay: 300
                        MouseArea { id: offTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                    }
                    Btn { text: "Fill all"; onClicked: page.paint(page.range(0, page.d.leds || 0)) }
                }
                /* Big glow for devices with only a few lights */
                Item {
                    visible: page.few && !page.painting
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.painting ? 0 : 260
                    Rectangle {
                        anchors.centerIn: parent
                        width: 250; height: 250; radius: 125
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.0) }
                            GradientStop { position: 0.5; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.10) }
                            GradientStop { position: 1.0; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.0) }
                        }
                        SequentialAnimation on scale { loops: Animation.Infinite; running: page.few && !app.softwareRendering && root.inFront
                            NumberAnimation { to: 1.06; duration: 2200; easing.type: Easing.InOutSine } NumberAnimation { to: 1.0; duration: 2200; easing.type: Easing.InOutSine } }
                    }
                    readonly property bool dark: (page.average.r + page.average.g + page.average.b) < 0.08
                    EffectFrame {
                        anchors.centerIn: parent
                        opacity: parent.dark ? 0.35 : 1
                        width: 168; height: 168; radius: 84
                        effect: 0
                        color: page.average
                        brightness: 100
                        glow: true
                        animate: false
                        Behavior on color { ColorAnimation { duration: 90 } }
                    }
                    Text {
                        visible: parent.dark
                        anchors.centerIn: parent
                        text: "Lights off"
                        color: theme.text2; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold
                    }
                }
                Repeater {
                    model: page.d.zones || []
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true }
                            Text { text: modelData.count + (modelData.count === 1 ? " LED" : " LEDs"); color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                            Btn { visible: page.painting; Layout.leftMargin: 8; implicitHeight: 28; text: "Fill zone"; variant: "ghost"; onClicked: page.paint(page.range(modelData.start, modelData.count)) }
                        }
                        ZoneLeds { Layout.fillWidth: true; info: modelData; leds: page.leds; painting: page.painting; onPaint: (i) => page.paint([i]) }
                        Rectangle { visible: index < (page.d.zones || []).length - 1; Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: theme.line }
                    }
                }
                Text { visible: (page.d.zones || []).length === 0; text: "This device has no lights to show."; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
            }
        }

        /*-------------------------------------------*\
        | Its own effect and colour                   |
        \*-------------------------------------------*/
        Card {
            Layout.preferredWidth: 400
            Layout.alignment: Qt.AlignTop
            implicitHeight: ctlCol.implicitHeight + 44
            ColumnLayout {
                id: ctlCol
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 22
                spacing: 14

                Overline { text: "EFFECT" }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: page.d.modes || []
                        Rectangle {
                            readonly property bool sel: page.d.mode === modelData.index
                            implicitHeight: 34; implicitWidth: modeRow.implicitWidth + 26; radius: 17
                            color: sel ? "#F2F2F5" : (mm.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.045))
                            border.color: sel ? "transparent" : theme.line
                            Behavior on color { ColorAnimation { duration: 140 } }
                            RowLayout {
                                id: modeRow; anchors.centerIn: parent; spacing: 6
                                Text { text: modelData.name; color: parent.parent.sel ? "#0B0B0F" : theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                                Rectangle { visible: modelData.flash; width: 6; height: 6; radius: 3; color: parent.parent.sel ? "#0B0B0F" : theme.accent }
                            }
                            Clickable { name: modelData.name; round: 17; id: mm; anchors.fill: parent; onClicked: app.setDeviceMode(modelData.index) }
                            ToolTip.visible: modelData.flash && mm.containsMouse
                            ToolTip.text: "Saved on the device itself, so it stays on with the PC off"
                            ToolTip.delay: 300
                        }
                    }
                }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.d.modeHint || ""; color: theme.text2; font.family: theme.body; font.pixelSize: 12; lineHeight: 1.2 }

                Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }

                Overline { text: "COLOUR" }
                Text { visible: !page.d.takesColor; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "This effect picks its own colours."; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                ColorPickerBox {
                    visible: page.d.takesColor === true
                    Layout.fillWidth: true
                    Layout.preferredHeight: 230
                    value: page.d.color || "#FF0000"
                    onPicked: (c) => app.setDeviceColor(c)
                }
                Flow {
                    visible: page.d.takesColor === true
                    Layout.fillWidth: true
                    spacing: 2
                    Repeater {
                        model: app.quickColors
                        Item {
                            width: 30; height: 30
                            Rectangle {
                                anchors.centerIn: parent; width: 24; height: 24; radius: 12
                                color: modelData.color
                                border.color: Qt.colorEqual(page.d.color, modelData.color) ? "#FFFFFF" : Qt.rgba(1, 1, 1, 0.14)
                                border.width: Qt.colorEqual(page.d.color, modelData.color) ? 2 : 1
                                scale: qm.containsMouse ? 1.1 : 1
                                Behavior on scale { NumberAnimation { duration: 100 } }
                            }
                            Clickable { name: "Colour " + modelData.color; round: 12; id: qm; anchors.fill: parent; onClicked: app.setDeviceColor(modelData.color) }
                        }
                    }
                }

                ColumnLayout {
                    visible: page.d.hasBrightness === true
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: (page.d.brightness || 0) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }; font.features: { "tnum": 1 } }
                    AccentSlider { Layout.fillWidth: true; value: page.d.brightness || 0; onMoved2: (v) => app.setDeviceBrightness(v) }
                }
                ColumnLayout {
                    visible: page.d.hasSpeed === true
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: (page.d.speed || 0) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }; font.features: { "tnum": 1 } }
                    AccentSlider { Layout.fillWidth: true; value: page.d.speed || 0; onMoved2: (v) => app.setDeviceSpeed(v) }
                }

                Btn {
                    visible: page.d.takesColor === true
                    Layout.fillWidth: true
                    text: "Use this colour on every device"
                    onClicked: app.deviceColorEverywhere()
                }
            }
        }
    }

    /* Rename, in the app */
    Sheet {
        id: renameSheet
        parent: page.parent ? page.parent : page
        title: "Rename device"
        subtitle: "Give it a name you'll recognise. Leave it empty to go back to " + (page.d.originalName || "its original name") + "."
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 46; radius: 14
            color: Qt.rgba(1, 1, 1, 0.05)
            border.color: renameField.activeFocus ? theme.tint(0.6) : theme.line
            TextField {
                id: renameField
                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
                placeholderText: page.d.originalName || ""
                placeholderTextColor: theme.muted
                color: theme.text
                font.family: theme.body; font.pixelSize: 14
                background: null
                selectByMouse: true
                maximumLength: 48
                onAccepted: { app.renameDevice(text.trim()); renameSheet.close() }
                Keys.onEscapePressed: renameSheet.close()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Btn { text: "Reset name"; variant: "ghost"; onClicked: { app.renameDevice(""); renameSheet.close() } }
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: renameSheet.close() }
            Btn { text: "Save"; variant: "primary"; onClicked: { app.renameDevice(renameField.text.trim()); renameSheet.close() } }
        }
    }

    /* Device info, in the app */
    Sheet {
        id: infoSheet
        parent: page.parent ? page.parent : page
        panelWidth: 560
        title: "Device info"
        subtitle: page.d.name || ""
        Repeater {
            model: page.d.details || []
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                Text { Layout.preferredWidth: 110; Layout.alignment: Qt.AlignTop; text: modelData.label; color: theme.muted; font.family: theme.body; font.pixelSize: 13 }
                Text { Layout.fillWidth: true; text: modelData.value; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium; wrapMode: Text.WrapAnywhere }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Item { Layout.fillWidth: true }
            Btn {
                text: "Copy all"
                onClicked: {
                    var lines = []
                    var list = page.d.details || []
                    for(var i = 0; i < list.length; i++) lines.push(list[i].label + ": " + list[i].value)
                    app.copyText(lines.join("\n"))
                }
            }
            Btn { text: "Done"; variant: "primary"; onClicked: infoSheet.close() }
        }
    }
}
