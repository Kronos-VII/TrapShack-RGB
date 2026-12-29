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

    /* A rescan makes every device anew: this one opens again once it is back, else the list does */
    property string key: ""
    readonly property bool gone: d.key === undefined
    onDChanged: if(d.key === undefined) Qt.callLater(find); else key = d.key
    Connections { target: app; function onDevicesChanged() { Qt.callLater(page.find) } function onTargetsChanged() { Qt.callLater(page.find) } }
    function find() {
        if(!gone || root.page !== "devices-detail") return
        var at = app.targets.findIndex(function(t) { return t.key === page.key })
        if(at >= 0) app.openDevice(at)
        else if(!app.scanning) root.go("devices")
    }

    /* Paint a few lights at once; the view answers with the live colours */
    function paint(list) { app.paintLeds(list, brush); var copy = leds.slice(); for(var i = 0; i < list.length; i++) copy[list[i]] = brush.toString(); leds = copy }
    /* How the lights were before each stroke, so it can be taken back */
    property var strokes: []
    function stroke() { strokes = strokes.slice(-29).concat([leds.slice()]) }
    function undo() { var last = strokes[strokes.length - 1]; strokes = strokes.slice(0, -1); app.showLeds(last); leds = last }
    onPaintingChanged: strokes = []
    onKeyChanged: strokes = []
    /* What each zone's lights may take up, so that together they fill the panel */
    readonly property real zoneRoom: {
        var zones = Math.max(1, (d.zones || []).length)
        return Math.max(px(82), (room - body.y - px(51) - liveHead.height - px(41) - (painting ? px(61) : few ? px(353) : 0)) / zones - px(71))
    }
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
        running: root.inFront && page.visible
        onTriggered: page.leds = app.deviceLeds()
    }

    /* Back and actions */
    RowLayout {
        Layout.fillWidth: true
        spacing: px(10)
        Btn { text: "All Devices"; icon: icons.left; onClicked: root.go("devices") }
        Item { Layout.fillWidth: true }
        Btn {
            readonly property bool blinks: page.d.index !== undefined && app.finding === page.d.index
            visible: page.d.findable === true
            text: blinks ? "Stop" : "Find It"; icon: icons.target; variant: blinks ? "primary" : "secondary"
            tip: blinks ? "" : "Its lights blink for a few seconds, so you can see which one it is"
            onClicked: app.findDevice(page.d.index)
        }
        Btn { text: "Rename"; variant: "ghost"; onClicked: { renameField.text = page.d.name || ""; renameSheet.open(); renameField.forceActiveFocus(); renameField.selectAll() } }
        Btn { text: "Device Info"; variant: "ghost"; onClicked: infoSheet.open() }
        Btn { text: "Advanced"; icon: icons.settings; onClicked: app.deviceAdvanced() }
    }

    /* Who it is, as it is lit */
    Card {
        Layout.fillWidth: true
        implicitHeight: px(154)
        HardwarePicture {
            id: picture
            x: px(13); y: px(10); width: px(243); height: parent.height - px(20)
            model: page.d.kind ? root.pictureOf(page.d) : ""
            screen: model === "cooler" && root.aios.length > 0 ? root.aios[0] : null
            effect: 0
            color: page.average
        }
        Column {
            anchors.left: picture.right; anchors.leftMargin: px(31); anchors.right: follow.visible ? follow.left : parent.right; anchors.rightMargin: px(26)
            anchors.verticalCenter: parent.verticalCenter
            spacing: px(6)
            Text { width: parent.width; text: page.d.title || ""; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontValue; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Text { width: parent.width; text: (page.d.leds || 0) + (page.d.leds === 1 ? " LED" : " LEDs") + "  \u00b7  " + (page.d.followsLook === false ? "Has its own colors" : "Follows your main look until you change it here"); color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; elide: Text.ElideRight }
            StatusDot { text: page.gone ? "Looking for it…" : "Connected"; shade: page.gone ? theme.muted : theme.good }
        }
        Btn { id: follow; visible: page.d.followsLook === false; anchors.right: parent.right; anchors.rightMargin: px(26); anchors.verticalCenter: parent.verticalCenter; text: "Follow Main Look"; onClicked: { page.painting = false; app.followMainLook() } }
    }

    GridLayout {
        id: body
        readonly property bool narrow: page.width < px(973)
        Layout.fillWidth: true
        columns: narrow ? 1 : 2
        columnSpacing: theme.gap; rowSpacing: theme.gap

        /* Live: every zone in its real shape */
        Card {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            implicitHeight: Math.max(liveCol.implicitHeight + px(51), body.narrow ? 0 : page.room - body.y)
            ColumnLayout {
                id: liveCol
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: px(26)
                spacing: px(20)
                RowLayout {
                    id: liveHead
                    Layout.fillWidth: true
                    Layout.preferredHeight: px(38)
                    Heading { Layout.fillWidth: true; text: page.painting ? "Paint" : "Live Lights" }
                    Btn { visible: page.painting; enabled: page.strokes.length > 0; text: "Undo"; implicitHeight: px(38); tip: "Takes back the last stroke"; onClicked: page.undo() }
                    Btn { visible: page.painting; Layout.leftMargin: px(8); Layout.rightMargin: px(8); text: "Fill All"; implicitHeight: px(38); onClicked: { page.stroke(); page.paint(page.range(0, page.d.leds || 0)) } }
                    Segmented {
                        visible: page.d.canPaint === true
                        small: true
                        options: [{ text: "Watch", value: false }, { text: "Paint", value: true }]
                        current: page.painting
                        onPicked: (v) => page.painting = v
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }
                /* Brush */
                RowLayout {
                    visible: page.painting
                    Layout.fillWidth: true
                    spacing: px(8)
                    Text { opacity: width < px(90) ? 0 : 1; text: "Drag across lights to color them."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; Layout.fillWidth: true; elide: Text.ElideRight }
                    Repeater {
                        model: ["#FF1A1A", "#FF7A00", "#FFD000", "#22DD55", "#00D5FF", "#2B6BFF", "#9B4DFF", "#FF3DB4", "#FFFFFF"]
                        ColorDot { swatch: modelData; name: "Paint with " + modelData; current: Qt.colorEqual(page.brush, modelData); onPicked: (c) => page.brush = c }
                    }
                    ColorButton { name: "Paint with any color"; value: page.brush; onPicked: (c) => page.brush = c }
                    Btn { icon: icons.power; implicitHeight: px(41); tip: "Off: paint lights dark"; onClicked: page.brush = "#000000" }
                }
                /* Big glow for devices with only a few lights */
                Item {
                    visible: page.few && !page.painting
                    Layout.fillWidth: true
                    Layout.preferredHeight: page.painting ? 0 : px(333)
                    Rectangle {
                        anchors.centerIn: parent
                        width: px(320); height: px(320); radius: px(160)
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.0) }
                            GradientStop { position: 0.5; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.10) }
                            GradientStop { position: 1.0; color: Qt.rgba(page.average.r, page.average.g, page.average.b, 0.0) }
                        }
                    }
                    readonly property bool dark: (page.average.r + page.average.g + page.average.b) < 0.08
                    Rectangle {
                        anchors.centerIn: parent
                        opacity: parent.dark ? 0.35 : 1
                        width: px(169); height: px(169); radius: px(84)
                        color: page.average
                        border.color: Qt.rgba(1, 1, 1, 0.14)
                        Behavior on color { ColorAnimation { duration: theme.quick } }
                    }
                    Text {
                        visible: parent.dark
                        anchors.centerIn: parent
                        text: "Lights off"
                        color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; font.weight: Font.DemiBold
                    }
                }
                Repeater {
                    model: page.d.zones || []
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: px(18)
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold; Layout.fillWidth: true }
                            Text { text: modelData.count + (modelData.count === 1 ? " LED" : " LEDs"); color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontSmall }
                            Btn { visible: page.painting; Layout.leftMargin: px(10); implicitHeight: px(36); text: "Fill Zone"; variant: "ghost"; onClicked: { page.stroke(); page.paint(page.range(modelData.start, modelData.count)) } }
                        }
                        ZoneLeds { Layout.fillWidth: true; info: modelData; leds: page.leds; room: page.zoneRoom; painting: page.painting; onStroke: page.stroke(); onPaint: (lights) => page.paint(lights) }
                        Rectangle { visible: index < (page.d.zones || []).length - 1; Layout.fillWidth: true; Layout.topMargin: px(8); height: 1; color: theme.line }
                    }
                }
                Text { visible: (page.d.zones || []).length === 0; text: "This device has no lights to show."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
            }
        }

        /* Its own effect and colour */
        Card {
            Layout.preferredWidth: body.narrow ? -1 : px(410)
            Layout.fillWidth: body.narrow
            Layout.alignment: Qt.AlignTop
            implicitHeight: Math.max(ctlCol.implicitHeight + px(51), body.narrow ? 0 : page.room - body.y)
            ColumnLayout {
                id: ctlCol
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: px(26)
                spacing: px(12)

                Heading { Layout.preferredHeight: liveHead.height; text: "Effect Settings" }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: px(10); rowSpacing: px(10)
                    Repeater {
                        model: page.d.modes || []
                        Choice {
                            Layout.fillWidth: true; Layout.preferredWidth: px(13)
                            implicitHeight: px(46)
                            text: modelData.name
                            tip: modelData.flash ? "Saved on the device itself, so it stays on with the PC off" : ""
                            on: page.d.mode === modelData.index
                            onClicked: app.setDeviceMode(modelData.index)
                        }
                    }
                }
                Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.d.modeHint || ""; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }

                Text { visible: !page.d.takesColor; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "This effect picks its own colors."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
                /* The wheel, and the usual colors and the exact one beside it */
                Row {
                    id: own
                    readonly property color now: page.d.color || "#FF0000"
                    visible: page.d.takesColor === true
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: px(6); Layout.bottomMargin: px(6)
                    spacing: px(20)
                    ColorPickerBox { width: px(174); height: width; value: own.now; onPicked: (c) => app.setDeviceColor(c) }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: px(13)
                        Grid {
                            columns: 4; spacing: px(5)
                            Repeater {
                                model: app.quickColors
                                ColorDot { swatch: modelData.color; current: Qt.colorEqual(own.now, modelData.color); onPicked: (c) => app.setDeviceColor(c) }
                            }
                        }
                        Row {
                            spacing: px(9)
                            Dropper { onPicked: (c) => app.setDeviceColor(c) }
                            HexField { width: px(114); height: px(38); leftPadding: px(9); rightPadding: px(6); font.pixelSize: theme.fontText; value: own.now; onPicked: (c) => app.setDeviceColor(c) }
                        }
                    }
                }

                Amount { visible: page.d.hasBrightness === true; title: "Brightness"; value: page.d.brightness || 0; onMoved: (v) => app.setDeviceBrightness(v) }
                Amount { visible: page.d.hasSpeed === true; title: "Speed"; value: page.d.speed || 0; onMoved: (v) => app.setDeviceSpeed(v) }

                Btn {
                    visible: page.d.takesColor === true
                    Layout.fillWidth: true; Layout.topMargin: px(5)
                    implicitHeight: px(46)
                    variant: "primary"
                    text: "Use on Every Device"
                    onClicked: app.deviceColorEverywhere()
                }
            }
        }
    }

    component Label: Text { color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
    component Amount: RowLayout {
        id: amount
        property string title
        property int value
        signal moved(int v)
        Layout.fillWidth: true
        spacing: px(13)
        Label { Layout.preferredWidth: px(100); text: amount.title }
        AccentSlider { Layout.fillWidth: true; value: amount.value; Accessible.name: amount.title; onMoved2: (v) => amount.moved(v) }
        Text { Layout.preferredWidth: px(56); horizontalAlignment: Text.AlignRight; text: amount.value + " %"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.features: { "tnum": 1 } }
    }

    /* Rename, in the app */
    Sheet {
        id: renameSheet
        parent: page.parent ? page.parent : page
        title: "Rename Device"
        subtitle: "Give it a name you'll recognize. Leave it empty to go back to " + (page.d.originalName || "its original name") + "."
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: px(59); radius: theme.r
            color: Qt.rgba(1, 1, 1, 0.05)
            border.color: renameField.activeFocus ? theme.accent : theme.line
            TextField {
                id: renameField
                anchors.fill: parent; anchors.leftMargin: px(18); anchors.rightMargin: px(18)
                placeholderText: page.d.originalName || ""
                placeholderTextColor: theme.muted
                color: theme.text
                font.family: theme.body; font.pixelSize: theme.fontLarge
                background: null
                selectByMouse: true
                maximumLength: 48
                onAccepted: { app.renameDevice(text.trim()); renameSheet.close() }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Btn { text: "Reset Name"; variant: "ghost"; onClicked: { app.renameDevice(""); renameSheet.close() } }
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: renameSheet.close() }
            Btn { text: "Save"; variant: "primary"; onClicked: { app.renameDevice(renameField.text.trim()); renameSheet.close() } }
        }
    }

    /* Device info, in the app */
    Sheet {
        id: infoSheet
        parent: page.parent ? page.parent : page
        panelWidth: px(717)
        title: "Device Info"
        subtitle: page.d.title || ""
        Repeater {
            model: page.d.details || []
            RowLayout {
                Layout.fillWidth: true
                spacing: px(20)
                Text { Layout.preferredWidth: px(141); Layout.alignment: Qt.AlignTop; text: modelData.label; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText }
                Text { Layout.fillWidth: true; text: modelData.value; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium; wrapMode: Text.WrapAnywhere }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: px(8)
            Item { Layout.fillWidth: true }
            Btn {
                text: "Copy All"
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
