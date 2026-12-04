import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

Page {
    PageHeader {
        title: "Home"
        subtitle: app.deviceCount + (app.deviceCount === 1 ? " device" : " devices") + " connected  ·  " + (app.isOn ? app.effectName : "Lights off")
        actions: [ Btn { text: app.scanning ? "Scanning…" : "Rescan"; icon: icons.refresh; onClicked: app.rescan() } ]
    }

    /* Hero: what's playing right now */
    Card {
        Layout.fillWidth: true
        implicitHeight: 236
        clip: true
        EffectPreview {
            anchors.fill: parent; anchors.margins: 1
            effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness * 0.55 : 0
            speed: app.speed; radius: 20; animate: true
            opacity: 0.55
        }
        Rectangle {
            anchors.fill: parent; radius: 20
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0;  color: Qt.rgba(0.03, 0.03, 0.045, 0.94) }
                GradientStop { position: 0.55; color: Qt.rgba(0.03, 0.03, 0.045, 0.70) }
                GradientStop { position: 1.0;  color: Qt.rgba(0.03, 0.03, 0.045, 0.15) }
            }
        }
        RowLayout {
            anchors.fill: parent
            anchors.margins: 28
            spacing: 32
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                RowLayout {
                    spacing: 8
                    Rectangle { width: 8; height: 8; radius: 4; color: app.isOn ? theme.accent : theme.muted }
                    Text { text: "NOW PLAYING"; color: theme.accent; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Bold; font.letterSpacing: 1.8 }
                }
                Text { text: app.lookTitle; color: theme.text; font.family: theme.display; font.pixelSize: 36; font.weight: Font.Bold; elide: Text.ElideRight; Layout.fillWidth: true }
                Text { text: app.lookDetail; color: theme.text2; font.family: theme.body; font.pixelSize: 14; elide: Text.ElideRight; Layout.fillWidth: true }
                Item { Layout.fillHeight: true }
                RowLayout {
                    spacing: 10
                    Btn { text: "Change colour"; icon: icons.colour; variant: "primary"; onClicked: root.go("colour") }
                    Btn { text: "Browse effects"; icon: icons.effects; onClicked: root.go("effects") }
                    Btn { text: app.isOn ? "Turn off" : "Turn on"; icon: icons.power; variant: "ghost"; onClicked: app.power() }
                }
            }
            ColumnLayout {
                Layout.preferredWidth: 300
                spacing: 18
                ColumnLayout {
                    spacing: 6; Layout.fillWidth: true
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.fillWidth: true }
                        Text { text: app.brightness + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold } }
                    AccentSlider { Layout.fillWidth: true; value: app.brightness; enabled: app.isOn; onMoved2: (v) => app.setBrightness(v) }
                }
                ColumnLayout {
                    spacing: 6; Layout.fillWidth: true
                    opacity: app.usesSpeed ? 1 : 0.35
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.fillWidth: true }
                        Text { text: app.usesSpeed ? app.speed + "%" : "—"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold } }
                    AccentSlider { Layout.fillWidth: true; value: app.speed; enabled: app.usesSpeed && app.isOn; onMoved2: (v) => app.setSpeed(v) }
                }
                RowLayout {
                    spacing: 8
                    Repeater {
                        model: app.quickColors
                        Rectangle {
                            width: 28; height: 28; radius: 14
                            color: modelData.color
                            border.color: Qt.colorEqual(app.color, modelData.color) ? "#FFFFFF" : Qt.rgba(1, 1, 1, 0.15)
                            border.width: Qt.colorEqual(app.color, modelData.color) ? 2.5 : 1
                            scale: swatchMouse.containsMouse ? 1.12 : 1
                            Behavior on scale { NumberAnimation { duration: 100 } }
                            MouseArea { id: swatchMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyColor(modelData.color) }
                        }
                    }
                }
            }
        }
    }

    /* Stats */
    RowLayout {
        Layout.fillWidth: true
        spacing: 16
        StatTile { title: "DEVICES"; icon: icons.devices; value: app.deviceCount > 0 ? 1 : 0; label: String(app.deviceCount); detail: app.scanning ? "Scanning…" : (app.deviceCount > 0 ? "All responding" : "None found yet") }
        StatTile { title: "CPU"; icon: icons.target; value: app.cpuTemp / 100; label: app.cpuTemp > 0 ? Math.round(app.cpuTemp) + "°" : "—"; ringColor: theme.tempColor(app.cpuTemp); detail: app.cpuName !== "" ? app.cpuName : "Temperature" }
        StatTile { title: "GPU"; icon: icons.gpu; value: app.gpuTemp / 100; label: app.gpuTemp > 0 ? Math.round(app.gpuTemp) + "°" : "—"; ringColor: theme.tempColor(app.gpuTemp); detail: app.gpuName !== "" ? app.gpuName : "Temperature" }
        StatTile {
            readonly property int spinning: { var n = 0; for(var i = 0; i < app.fans.length; i++) if(app.fans[i].rpm > 50) n++; return n }
            title: "FANS"; icon: icons.fan
            value: app.fans.length > 0 ? spinning / app.fans.length : 0
            label: app.fans.length > 0 ? spinning + "/" + app.fans.length : "—"
            detail: app.fansEnabled ? "Preset: " + app.fanPreset.charAt(0).toUpperCase() + app.fanPreset.slice(1) : "Fan control off"
        }
    }

    /* Devices */
    RowLayout {
        Layout.fillWidth: true
        Text { text: "Your devices"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.fillWidth: true }
        Btn { text: "View all"; variant: "ghost"; implicitHeight: 34; onClicked: root.go("devices") }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(1, Math.floor(width / 300))
        columnSpacing: 14; rowSpacing: 14
        Repeater {
            model: app.devices.slice(0, 6)
            DeviceTile { Layout.fillWidth: true; device: modelData; compact: true }
        }
    }
    Text {
        visible: app.deviceCount === 0
        text: app.scanning ? "Looking for your RGB hardware…" : "No RGB devices found yet. Press Rescan once other RGB apps are closed."
        color: theme.text2; font.family: theme.body; font.pixelSize: 14
    }

    /* Fans */
    RowLayout {
        Layout.fillWidth: true
        visible: app.fans.length > 0
        Text { text: "Fans"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.fillWidth: true }
        Btn { text: "Fan control"; variant: "ghost"; implicitHeight: 34; onClicked: root.go("fans") }
    }
    GridLayout {
        Layout.fillWidth: true
        visible: app.fans.length > 0
        columns: Math.max(1, Math.floor(width / 220))
        columnSpacing: 14; rowSpacing: 14
        Repeater {
            model: app.fans.slice(0, 8)
            Card {
                Layout.fillWidth: true
                implicitHeight: 84
                RowLayout {
                    anchors.fill: parent; anchors.margins: 12; spacing: 12
                    SpinningFan { size: 56; rpm: modelData.rpm; color: modelData.gpu ? "#22C55E" : theme.accent }
                    ColumnLayout {
                        spacing: 2; Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Text { text: modelData.hasRpm && modelData.rpm >= 0 ? Math.round(modelData.rpm) + " RPM" : (modelData.percent >= 0 ? Math.round(modelData.percent) + "%" : "—"); color: theme.text2; font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold }
                    }
                }
            }
        }
    }
}
