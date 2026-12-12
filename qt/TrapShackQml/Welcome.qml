import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* First start: a short guided setup over the app.
   Devices, a look, fans, startup, then anything worth knowing */
Item {
    id: welcome
    anchors.fill: parent
    z: 200
    visible: opacity > 0
    opacity: 0
    Behavior on opacity { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

    property int step: 0
    property string fans: ""
    property bool service: true
    property int look: -1
    readonly property bool hasNotes: app.dynamicLighting || app.conflicts.length > 0
    readonly property int steps: hasNotes ? 5 : 4

    function open()  { step = 0; look = -1; fans = app.fansEnabled && app.fanPreset !== "" ? app.fanPreset : "balanced"; service = app.settings.serviceSupported === true; opacity = 1 }
    function finish(){ app.finishWelcome(service, fans); opacity = 0; app.toast("You're all set") }
    function next()  { if(step >= steps - 1) finish(); else step++ }

    Connections { target: app; function onWelcomeRequested() { welcome.open() } function onWelcomeDismissRequested() { welcome.opacity = 0 } }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.02, 0.03, 0.86)
        MouseArea { anchors.fill: parent; hoverEnabled: true }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.min(parent.width - (parent.width < 900 ? 32 : 80), 760)
        height: Math.min(parent.height - (parent.height < 700 ? 24 : 60), 560)
        radius: 30
        color: "#111116"
        border.color: theme.lineHi
        clip: true
        scale: 0.97 + 0.03 * welcome.opacity

        /* A thin line of the accent along the top */
        Rectangle {
            anchors.top: parent.top; anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 1
            width: parent.width * 0.6; height: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: theme.tint(0.7) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: panel.height < 520 || panel.width < 600 ? 22 : 36
            spacing: 0

            /* Progress */
            RowLayout {
                spacing: 6
                Repeater {
                    model: welcome.steps
                    Rectangle {
                        width: index === welcome.step ? 26 : 8; height: 8; radius: 4
                        color: index <= welcome.step ? theme.accent : Qt.rgba(1, 1, 1, 0.12)
                        Behavior on width { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                        Behavior on color { ColorAnimation { duration: 220 } }
                    }
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Skip setup"
                    color: skip.containsMouse ? theme.text : theme.muted
                    font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium
                    MouseArea { id: skip; anchors.fill: parent; anchors.margins: -6; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { app.finishWelcome(false, ""); welcome.opacity = 0 } }
                }
            }

            Overline {
                Layout.topMargin: 26
                text: ["WELCOME", "YOUR LOOK", "FANS", "STARTUP", "GOOD TO KNOW"][welcome.step]
                color: theme.accent
            }
            Text {
                Layout.topMargin: 8
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: [app.scanning ? "Looking for your RGB…" : (app.deviceCount === 1 ? "We found 1 device" : app.deviceCount > 0 ? "We found " + app.deviceCount + " devices" : "No devices found yet"),
                       "Pick a look to start with",
                       "How should your fans run?",
                       "Keep your lighting after restarts",
                       "A couple of things to check"][welcome.step]
                color: theme.text; font.family: theme.display; font.pixelSize: panel.height < 520 ? 24 : 30; font.weight: Font.Bold
            }
            Text {
                Layout.topMargin: 8
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                lineHeight: 1.25
                text: ["TrapShack RGB controls them all from one place, whatever the brand. More can be added any time from Devices.",
                       "It goes on every device at once. You can change it whenever you like.",
                       "Presets follow your CPU and GPU temperature. You can tune each fan later on the Fans page.",
                       "A tiny background service restores your lighting when the PC starts and after sleep, without the app open.",
                       "These can stop some lights from listening to TrapShack RGB."][welcome.step]
                color: theme.text2; font.family: theme.body; font.pixelSize: 14
            }

            /* Step content: scrolls when it doesn't fit (small windows, several
               apps to flag), so nothing is ever cut off */
            Flickable {
                id: stepArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: panel.height < 520 ? 14 : 22
                clip: true
                contentWidth: width - 14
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
                Connections { target: welcome; function onStepChanged() { stepArea.contentY = 0 } }

                /* 0: devices */
                Flow {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 0
                    spacing: 10
                    Repeater {
                        model: app.devices
                        Rectangle {
                            height: 52; radius: 16
                            width: Math.min(300, dRow.implicitWidth + 32)
                            color: Qt.rgba(1, 1, 1, 0.04); border.color: theme.line
                            opacity: 0
                            Component.onCompleted: appear.start()
                            NumberAnimation on opacity { id: appear; running: false; from: 0; to: 1; duration: 300 + index * 60 }
                            RowLayout {
                                id: dRow
                                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 16
                                spacing: 12
                                DeviceIcon { kind: modelData.kind; size: 22 }
                                ColumnLayout {
                                    spacing: 1
                                    Text { Layout.maximumWidth: 220; text: modelData.name; elide: Text.ElideRight; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                                    Text { text: modelData.type; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                                }
                            }
                        }
                    }
                    Rectangle {
                        visible: app.scanning
                        width: 160; height: 52; radius: 16
                        color: Qt.rgba(1, 1, 1, 0.03); border.color: theme.line
                        SequentialAnimation on opacity { loops: Animation.Infinite; running: app.scanning; NumberAnimation { to: 0.4; duration: 700 } NumberAnimation { to: 1; duration: 700 } }
                        Text { anchors.centerIn: parent; text: "Scanning…"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                    }
                }

                /* 1: look */
                GridLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 1
                    columns: 4
                    columnSpacing: 14; rowSpacing: 16
                    Repeater {
                        model: Math.min(8, app.quickLooks.length)
                        ColumnLayout {
                            readonly property var look: app.quickLooks[index]
                            readonly property bool sel: welcome.look === index
                            Layout.fillWidth: true
                            spacing: 8
                            Item {
                                Layout.alignment: Qt.AlignHCenter
                                width: 84; height: 84
                                Rectangle { anchors.fill: parent; radius: 42; color: "transparent"; border.width: 2; border.color: parent.parent.sel ? "#FFFFFF" : "transparent" }
                                EffectFrame {
                                    anchors.centerIn: parent
                                    width: 72; height: 72; radius: 36
                                    effect: look.effect; color: look.color; brightness: look.brightness; speed: look.speed
                                    animate: welcome.visible && (lm.containsMouse || parent.parent.sel)
                                    glow: true
                                    scale: lm.containsMouse ? 1.06 : 1
                                    Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                                }
                                MouseArea { id: lm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                    onClicked: { welcome.look = index; app.applyQuickLook(index) } }
                            }
                            Text { Layout.alignment: Qt.AlignHCenter; text: look.name; color: parent.sel ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                        }
                    }
                }

                /* 2: fans */
                GridLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 2
                    columns: 2
                    columnSpacing: 12; rowSpacing: 12
                    Repeater {
                        model: [
                            { key: "quiet",       name: "Quiet",       text: "Slow and silent until things get warm." },
                            { key: "balanced",    name: "Balanced",    text: "A good mix of quiet and cool. Recommended." },
                            { key: "performance", name: "Performance", text: "Cooler under load, a little louder." },
                            { key: "bios",        name: "Leave to BIOS", text: "TrapShack RGB won't touch your fans." }
                        ]
                        Rectangle {
                            readonly property bool sel: welcome.fans === modelData.key
                            Layout.fillWidth: true
                            implicitHeight: 84
                            radius: 18
                            color: sel ? theme.tint(0.10) : (fm.containsMouse ? Qt.rgba(1, 1, 1, 0.05) : Qt.rgba(1, 1, 1, 0.03))
                            border.color: sel ? theme.tint(0.45) : theme.line
                            Behavior on color { ColorAnimation { duration: 140 } }
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 18
                                spacing: 14
                                SpinningFan { size: 30; rpm: parent.parent.sel && modelData.key !== "bios" ? 900 : 0; color: parent.parent.sel ? theme.accent : theme.text2 }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3
                                    Text { text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold }
                                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.text; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                                }
                            }
                            MouseArea { id: fm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: welcome.fans = modelData.key }
                        }
                    }
                }

                /* 3: startup */
                ColumnLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 3
                    spacing: 12
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 92
                        radius: 18
                        color: Qt.rgba(1, 1, 1, 0.035); border.color: welcome.service ? theme.tint(0.35) : theme.line
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 20
                            spacing: 16
                            Rectangle {
                                width: 46; height: 46; radius: 23
                                color: theme.tint(welcome.service ? 0.16 : 0.06)
                                Icon { anchors.centerIn: parent; path: icons.power; size: 20; color: welcome.service ? theme.accent : theme.text2 }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Text { text: "Restore my lighting at startup"; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold }
                                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: 12
                                    text: app.settings.serviceSupported === true ? "Also unlocks motherboard and RAM lighting. Windows asks for permission once." : "Not available on this system." }
                            }
                            Toggle { name: "Restore my lighting at startup"; enabled: app.settings.serviceSupported === true; checked: welcome.service; onToggled: (on) => welcome.service = on }
                        }
                    }
                }

                /* 4: good to know */
                ColumnLayout {
                    anchors.left: parent.left; anchors.right: parent.right
                    visible: welcome.step === 4
                    spacing: 10
                    Rectangle {
                        visible: app.dynamicLighting
                        Layout.fillWidth: true
                        implicitHeight: dl.implicitHeight + 32
                        radius: 18
                        color: Qt.rgba(1, 1, 1, 0.035); border.color: theme.line
                        RowLayout {
                            id: dl
                            anchors.fill: parent; anchors.margins: 16
                            spacing: 14
                            Icon { path: icons.alert; size: 20; color: theme.warn }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Text { text: "Windows Dynamic Lighting is on"; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
                                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Turn off \"Use Dynamic Lighting on my devices\" so it doesn't take over."; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                            }
                            Btn { text: "Open"; onClicked: Qt.openUrlExternally("ms-settings:personalization-lighting") }
                        }
                    }
                    Repeater {
                        model: app.conflicts
                        Rectangle {
                            visible: !modelData.ignored
                            Layout.fillWidth: true
                            implicitHeight: cr.implicitHeight + 32
                            radius: 18
                            color: Qt.rgba(1, 1, 1, 0.035); border.color: theme.line
                            RowLayout {
                                id: cr
                                anchors.fill: parent; anchors.margins: 16
                                spacing: 14
                                Icon { path: icons.alert; size: 20; color: theme.warn }
                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 2
                                    Text { text: modelData.name + " is running"; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
                                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: modelData.text; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                                }
                                ColumnLayout {
                                    spacing: 6
                                    Btn { visible: modelData.canStop === true; text: "Close it"; implicitHeight: 34; onClicked: app.turnOffConflict(modelData.id) }
                                    Btn { text: "Ignore"; variant: "ghost"; implicitHeight: 34; Layout.fillWidth: true; onClicked: app.ignoreConflict(modelData.id, true) }
                                }
                            }
                        }
                    }
                }
            }

            /* Buttons */
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 18
                Btn { visible: welcome.step > 0; text: "Back"; variant: "ghost"; onClicked: welcome.step-- }
                Item { Layout.fillWidth: true }
                Btn {
                    variant: "primary"
                    text: welcome.step === welcome.steps - 1 ? "Finish" : (welcome.step === 0 ? "Let's go" : "Continue")
                    onClicked: welcome.next()
                }
            }
        }
    }
}
