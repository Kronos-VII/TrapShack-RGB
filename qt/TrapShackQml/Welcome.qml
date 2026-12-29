import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* First start: a short guided setup over the app.
   Devices, a look, fans, startup, then anything worth knowing */
FocusScope {
    id: welcome
    anchors.fill: parent
    z: 200
    visible: opacity > 0
    opacity: 0
    Behavior on opacity { NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }

    HoldKeys { id: keys }

    property int step: 0
    property string fans: ""
    property bool service: true
    property int look: -1
    readonly property var notes: app.conflicts.filter(function(c) { return !c.ignored && c.relevant })
    readonly property bool hasNotes: app.dynamicLighting || notes.length > 0
    /* Only what this PC has a use for is asked: fans it can run, a service that isn't there yet, things in the way */
    readonly property bool hasFans: app.fansProblem !== "" || app.fans.length > 0
    readonly property bool asksService: app.settings.serviceSupported === true && app.settings.serviceOn !== true
    readonly property var steps: [0, 1, 2, 3, 4].filter(function(s) { return s < 2 || s === step || (s === 2 ? hasFans : s === 3 ? asksService : hasNotes) })
    readonly property int at: steps.indexOf(step)

    /* The first time it recommends; opened again it starts from how things are, and leaves the
       fans alone while they aren't known */
    function open()  {
        var again = app.settings.setupDone === true
        step = 0; look = -1
        fans = again && app.fansProblem !== "" ? "" : app.fansEnabled && app.fanPreset !== "" ? app.fanPreset : again ? "bios" : "balanced"
        service = !again
        opacity = 1; keys.on = true
    }
    function hide()  { opacity = 0; keys.on = false }
    function finish(){ app.finishWelcome(service && asksService, hasFans ? fans : ""); hide(); app.toast("You're all set") }
    function next()  { if(at >= steps.length - 1) finish(); else step = steps[at + 1] }

    Connections { target: app; function onWelcomeRequested() { welcome.open() } function onWelcomeDismissRequested() { welcome.hide() } }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.02, 0.03, 0.86)
        MouseArea { anchors.fill: parent; hoverEnabled: true }
    }

    Card {
        id: panel
        look: SurfaceArt.Panel
        anchors.centerIn: parent
        width: Math.min(parent.width - (parent.width < px(1152) ? px(41) : px(102)), px(973))
        height: Math.min(parent.height - (parent.height < px(896) ? px(31) : px(77)), px(660))
        scale: 0.97 + 0.03 * welcome.opacity

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: panel.height < px(560) || panel.width < px(768) ? px(28) : px(46)
            spacing: 0

            /* Progress */
            RowLayout {
                spacing: px(8)
                Repeater {
                    model: welcome.steps.length
                    Rectangle {
                        implicitWidth: index === welcome.at ? px(33) : px(10); implicitHeight: px(10); radius: px(5)
                        color: index <= welcome.at ? theme.accent : Qt.rgba(1, 1, 1, 0.12)
                        Behavior on implicitWidth { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
                        Behavior on color { ColorAnimation { duration: 200 } }
                    }
                }
                Item { Layout.fillWidth: true }
                Btn { text: app.settings.setupDone === true ? "Close" : "Skip Setup"; variant: "ghost"; implicitHeight: px(41); Layout.rightMargin: -px(20); onClicked: { app.finishWelcome(false, ""); welcome.hide() } }
            }

            Text {
                Layout.topMargin: px(26)
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: [app.scanning ? "Looking for your RGB…" : (root.connected === 1 ? "We found 1 device" : root.connected > 0 ? "We found " + root.connected + " devices" : "No devices found yet"),
                       "Pick a look to start with",
                       "How should your fans run?",
                       "Keep your lighting after restarts",
                       "A couple of things to check"][welcome.step]
                color: theme.text; font.family: theme.display; font.pixelSize: panel.height < px(570) ? theme.fontFigure : theme.fontTitle; font.weight: Font.DemiBold
            }
            Text {
                Layout.topMargin: px(10)
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                lineHeight: 1.25
                text: [root.connected > 0 ? "TrapShack RGB runs your lights from one place. More can be added any time from Devices." : "Temperatures and fans work without any. Lights can be added any time from Devices.",
                       "It goes on every device at once. You can change it whenever you like.",
                       "Presets follow your CPU and GPU temperature. Fan & Pump then asks what is on each plug, so a pump is never run like a fan.",
                       "A tiny background service restores your lighting when the PC starts and after sleep, without the app open.",
                       "These can stop some lights from listening to TrapShack RGB."][welcome.step]
                color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
            }

            /* Step content: scrolls when it doesn't fit (small windows, several
               apps to flag), so nothing is ever cut off */
            Flickable {
                id: stepArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: panel.height < px(560) ? px(5) : px(15); Layout.leftMargin: -px(13); Layout.rightMargin: -px(13)
                clip: true
                contentWidth: width - px(26)
                /* Room for the light round a chosen one */
                leftMargin: px(13); topMargin: px(13); contentX: -px(13); contentY: -px(13)
                contentHeight: {
                    var h = 0
                    for(var i = 0; i < contentItem.children.length; i++) {
                        var c = contentItem.children[i]
                        if(c.visible) h = Math.max(h, c.y + c.height)
                    }
                    return h + 4
                }
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: stepArea.contentHeight > stepArea.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                Connections { target: welcome; function onStepChanged() { stepArea.contentY = -stepArea.topMargin } }

                /* 0: devices */
                Flow {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 0
                    spacing: px(13)
                    component Found: Item {
                        property alias icon: sign.path
                        property alias text: called.text
                        property int place: 0
                        height: px(67); width: Math.min(px(384), dRow.implicitWidth + px(41))
                        Surface { look: SurfaceArt.Tile }
                        NumberAnimation on opacity { from: 0; to: 1; duration: 160 + place * 40 }
                        RowLayout {
                            id: dRow
                            anchors.fill: parent; anchors.leftMargin: px(18); anchors.rightMargin: px(20)
                            spacing: px(15)
                            Icon { id: sign; size: px(28); stroke: 1.5; color: theme.text }
                            Text { id: called; Layout.maximumWidth: px(282); elide: Text.ElideRight; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                        }
                    }
                    /* By count: their readings change every few seconds, and the tiles stay */
                    Repeater { model: root.aios.length; Found { icon: icons.cooler; text: root.aios[index] ? root.realName(root.aios[index]) : ""; place: index } }
                    Repeater { model: root.bars.length; Found { icon: icons.barscreen; text: root.bars[index] ? root.realName(root.bars[index]) : ""; place: root.aios.length + index } }
                    Repeater { model: app.devices; Found { icon: icons.device(modelData.kind); text: modelData.title; place: root.aios.length + root.bars.length + index } }
                    Rectangle {
                        visible: app.scanning
                        width: px(205); height: px(67); radius: theme.r
                        color: Qt.rgba(1, 1, 1, 0.03); border.color: theme.line
                        SequentialAnimation on opacity { loops: Animation.Infinite; running: app.scanning && !app.reducedMotion; NumberAnimation { to: 0.4; duration: 700 } NumberAnimation { to: 1; duration: 700 } }
                        Text { anchors.centerIn: parent; text: "Scanning…"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
                    }
                }

                /* Nothing there: what helps, instead of an empty page */
                Item {
                    anchors.left: parent.left; anchors.right: parent.right
                    height: none.implicitHeight + px(52)
                    visible: welcome.step === 0 && !app.scanning && root.connected === 0
                    Surface { look: SurfaceArt.Tile }
                    RowLayout {
                        id: none
                        anchors.fill: parent; anchors.margins: px(26)
                        spacing: px(20)
                        Icon { path: icons.devices; size: px(36); stroke: 1.5; color: theme.text }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: px(4)
                            Text { text: "Nothing Answered"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Close other lighting apps and check the USB cables, then look again. Or go on and add devices later."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                        }
                        Btn { text: app.userScan ? "Looking…" : "Look Again"; icon: icons.refresh; enabled: !app.userScan; onClicked: app.rescan() }
                    }
                }

                /* 1: look */
                GridLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 1
                    columns: 4
                    columnSpacing: px(10); rowSpacing: px(10)
                    Repeater {
                        model: Math.min(8, app.quickLooks.length)
                        EffectTile {
                            readonly property var look: app.quickLooks[index]
                            Layout.fillWidth: true; Layout.preferredWidth: px(128); Layout.preferredHeight: px(118)
                            effect: look.effect; color: look.color; second: look.second; title: look.name
                            active: welcome.look < 0 ? root.plays(look) : welcome.look === index
                            onClicked: { welcome.look = index; app.applyQuickLook(look.index) }
                        }
                    }
                }

                /* 2: fans */
                GridLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 2
                    columns: 2
                    columnSpacing: px(15); rowSpacing: px(15)
                    Repeater {
                        model: [
                            { key: "quiet",       name: "Silent",      text: "Slow and silent until things get warm." },
                            { key: "balanced",    name: "Balanced",    text: "A good mix of quiet and cool. Recommended." },
                            { key: "performance", name: "Performance", text: "Cooler under load, a little louder." },
                            { key: "bios",        name: "Motherboard", text: "TrapShack RGB won't touch your fans." }
                        ]
                        Item {
                            id: plan
                            readonly property bool sel: welcome.fans === modelData.key
                            Layout.fillWidth: true; Layout.preferredWidth: px(13)
                            implicitHeight: px(113)
                            Surface { look: plan.sel ? SurfaceArt.TileOn : SurfaceArt.Tile; hovered: fm.containsMouse }
                            RowLayout {
                                anchors.fill: parent; anchors.margins: px(23)
                                spacing: px(18)
                                Icon { path: modelData.key === "bios" ? icons.board : icons.preset(modelData.key); size: px(38); stroke: 1.5; color: theme.text }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: px(4)
                                    Text { text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.text; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                                }
                            }
                            Clickable { id: fm; name: modelData.name; round: theme.r; anchors.fill: parent; onClicked: welcome.fans = modelData.key }
                        }
                    }
                }

                /* 3: startup */
                ColumnLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 3
                    spacing: px(15)
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: px(118)
                        Surface { look: SurfaceArt.Tile }
                        RowLayout {
                            anchors.fill: parent; anchors.margins: px(26)
                            spacing: px(20)
                            Icon { path: icons.power; size: px(36); stroke: 1.5; color: welcome.service ? theme.accent : theme.text }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: px(4)
                                Text { text: "Restore Lighting at Startup"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall
                                    text: "Also unlocks motherboard and RAM lighting. Windows asks for permission once." }
                            }
                            Toggle { name: "Restore Lighting at Startup"; checked: welcome.service; onToggled: (on) => welcome.service = on }
                        }
                    }
                }

                /* 4: good to know */
                ColumnLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 4
                    spacing: px(13)
                    Item {
                        visible: app.dynamicLighting
                        Layout.fillWidth: true
                        implicitHeight: dl.implicitHeight + px(41)
                        Surface { look: SurfaceArt.Tile }
                        RowLayout {
                            id: dl
                            anchors.fill: parent; anchors.margins: px(20)
                            spacing: px(18)
                            Icon { path: icons.alert; size: px(26); color: theme.warn }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Text { text: "Windows Dynamic Lighting Is On"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Turn off \"Use Dynamic Lighting on my devices\" so it doesn't take over."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                            }
                            Btn { text: "Open"; onClicked: Qt.openUrlExternally("ms-settings:personalization-lighting") }
                        }
                    }
                    Text {
                        visible: !welcome.hasNotes
                        text: "All sorted. Nothing left to check."
                        color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge
                    }
                    Repeater {
                        model: welcome.notes
                        Item {
                            Layout.fillWidth: true
                            implicitHeight: cr.implicitHeight + px(41)
                            Surface { look: SurfaceArt.Tile }
                            RowLayout {
                                id: cr
                                anchors.fill: parent; anchors.margins: px(20)
                                spacing: px(18)
                                Icon { path: icons.alert; size: px(26); color: theme.warn }
                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 2
                                    Text { text: modelData.name + " is running"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.text; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                                }
                                ColumnLayout {
                                    spacing: px(8)
                                    Btn { visible: modelData.canStop === true; text: "Close App"; implicitHeight: px(44); onClicked: app.turnOffConflict(modelData.id) }
                                    Btn { text: "Ignore"; variant: "ghost"; implicitHeight: px(44); Layout.fillWidth: true; onClicked: app.ignoreConflict(modelData.id, true) }
                                }
                            }
                        }
                    }
                }
            }

            /* Buttons */
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: px(23)
                Btn { visible: welcome.step > 0; text: "Back"; variant: "ghost"; Layout.leftMargin: -px(20); onClicked: welcome.step = welcome.steps[welcome.at - 1] }
                Item { Layout.fillWidth: true }
                Btn {
                    variant: "primary"
                    text: welcome.at === welcome.steps.length - 1 ? "Finish" : (welcome.step === 0 ? "Get Started" : "Continue")
                    onClicked: welcome.next()
                }
            }
        }
    }
}
