import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

ScrollPage {
    id: page

    readonly property string greeting: {
        var h = new Date().getHours()
        return h < 5 ? "Late night" : h < 12 ? "Good morning" : h < 18 ? "Good afternoon" : "Good evening"
    }
    readonly property var kinds: {
        var out = []
        for(var i = 0; i < app.devices.length; i++) if(out.indexOf(app.devices[i].kind) < 0) out.push(app.devices[i].kind)
        return out
    }
    readonly property int ramSticks: app.devices.filter(function(d) { return d.kind === "ram" }).length
    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu && !f.pump })
    readonly property int spinning: { var n = 0; for(var i = 0; i < app.fans.length; i++) if(app.fans[i].rpm > 50) n++; return n }

    PageHeader {
        title: page.greeting
        subtitle: (app.deviceCount > 0 ? app.deviceCount + (app.deviceCount === 1 ? " device" : " devices") + " lit" : "No devices yet")
                  + "  ·  " + (app.isOn ? app.lookTitle : "Lights off")
                  + (app.fans.length > 0 && app.fansEnabled ? "  ·  Fans " + app.fanPreset : "")
        actions: [ Btn { text: app.scanning ? "Scanning…" : "Rescan"; icon: icons.refresh; onClicked: app.rescan() } ]
    }

    /*---------------------------------------------------*\
    | Row one: your PC, and what's playing                |
    \*---------------------------------------------------*/
    GridLayout {
        id: rowOne
        Layout.fillWidth: true
        columns: width > 900 ? 2 : 1
        columnSpacing: 16; rowSpacing: 16

        Tile {
            id: pcTile
            order: 0
            Layout.fillWidth: true
            /* Fill the window: the picture is the centrepiece */
            implicitHeight: Math.max(rowOne.columns === 2 ? 420 : 340, Math.min(580, page.height - 150 - 170))
            clip: true

            PcScene {
                id: scene
                anchors.fill: parent
                anchors.topMargin: 44
                anchors.bottomMargin: 8
                effect: app.effect; color: app.color; brightness: app.brightness; speed: app.speed
                lit: app.isOn
                kinds: page.kinds
                ramSticks: Math.max(2, page.ramSticks * 2)
                caseFans: page.caseFans.length > 0 ? page.caseFans.length : 3

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: scene.hoverPart !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onPositionChanged: (m) => { scene.hoverPart = scene.partAt(m.x, m.y); tip.x = m.x + 14; tip.y = m.y - 34 }
                    onExited: scene.hoverPart = ""
                    onClicked: if(scene.hoverPart !== "") app.openDeviceKind(scene.hoverPart)
                }

                /* Real rotors in the case fans, at their real speeds */
                Repeater {
                    model: { scene.width; scene.height; scene.caseFans; scene.kinds; return scene.fanSpots() }
                    FanRotor {
                        readonly property var fan: index < page.caseFans.length ? page.caseFans[index] : null
                        x: modelData.x - width / 2; y: modelData.y - height / 2
                        width: modelData.r * 1.9; height: width
                        rpm: fan ? fan.rpm : 0
                        color: "#6E6E7C"
                        blades: 9
                    }
                }

                Rectangle {
                    id: tip
                    visible: scene.hoverPart !== ""
                    implicitWidth: tipText.implicitWidth + 20; implicitHeight: 26; radius: 13
                    color: Qt.rgba(0.07, 0.07, 0.09, 0.94)
                    border.color: theme.lineHi
                    Text { id: tipText; anchors.centerIn: parent; text: scene.partLabel(scene.hoverPart) + "  ›"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
                }
            }

            /* A soft reflection passes over the glass now and then */
            Rectangle {
                id: sheen
                visible: !app.softwareRendering
                width: parent.width * 0.35; height: parent.height * 2.2
                y: -parent.height * 0.6
                rotation: 20
                opacity: 0.9
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.035) }
                    GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
                }
                SequentialAnimation on x {
                    running: sheen.visible && Qt.application.state === Qt.ApplicationActive
                    loops: Animation.Infinite
                    NumberAnimation { from: -pcTile.width * 0.6; to: pcTile.width * 1.2; duration: 2600; easing.type: Easing.InOutSine }
                    PauseAnimation { duration: 7000 }
                }
            }

            RowLayout {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 18
                Text { text: "YOUR SETUP"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.8; Layout.fillWidth: true }
                Text { text: app.deviceCount > 0 ? "Hover a part to open it" : ""; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
            }
        }

        Tile {
            order: 1
            Layout.preferredWidth: rowOne.columns === 2 ? 330 : -1
            Layout.fillWidth: rowOne.columns === 1
            Layout.fillHeight: true
            implicitHeight: 404

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "NOW PLAYING"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.8; Layout.fillWidth: true }
                    Rectangle {
                        width: 40; height: 24; radius: 12
                        color: app.isOn ? theme.tint(0.16) : Qt.rgba(1, 1, 1, 0.06)
                        border.color: app.isOn ? theme.tint(0.45) : theme.line
                        Icon { anchors.centerIn: parent; path: icons.power; size: 13; stroke: 2.2; color: app.isOn ? theme.accent : theme.text2 }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.power() }
                    }
                }

                EffectFrame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 72
                    effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness : 0
                    speed: app.speed; animate: true
                }

                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; text: app.lookTitle; color: theme.text; font.family: theme.display; font.pixelSize: 24; font.weight: Font.Bold; elide: Text.ElideRight }
                    Text { Layout.fillWidth: true; text: app.lookDetail; color: theme.text2; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
                }

                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: app.brightness + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 } } }
                    AccentSlider { Layout.fillWidth: true; value: app.brightness; enabled: app.isOn; onMoved2: (v) => app.setBrightness(v) }
                }
                ColumnLayout {
                    spacing: 2; Layout.fillWidth: true
                    opacity: app.usesSpeed ? 1 : 0.45
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: app.usesSpeed ? app.speed + "%" : "Not used"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 } } }
                    AccentSlider { Layout.fillWidth: true; value: app.speed; enabled: app.usesSpeed && app.isOn; onMoved2: (v) => app.setSpeed(v) }
                }

                Item { Layout.fillHeight: true }

                Row {
                    Layout.fillWidth: true
                    spacing: 0
                    clip: true
                    Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; size: 16 } }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Btn { Layout.fillWidth: true; text: "Colour"; icon: icons.colour; variant: "primary"; onClicked: root.go("colour") }
                    Btn { Layout.fillWidth: true; text: "Effects"; icon: icons.effects; onClicked: root.go("effects") }
                }
            }
        }
    }

    /*---------------------------------------------------*\
    | Row two: temperatures, fans, devices                |
    \*---------------------------------------------------*/
    GridLayout {
        Layout.fillWidth: true
        columns: width > 1060 ? 4 : 2
        columnSpacing: 16; rowSpacing: 16

        Repeater {
            model: [
                { label: "CPU", t: app.cpuTemp, name: app.cpuName, icon: icons.target },
                { label: "GPU", t: app.gpuTemp, name: app.gpuName, icon: icons.gpu }
            ]
            Tile {
                id: tempTile
                order: 2 + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 150
                interactive: true
                onClicked: root.go("fans")

                /* The reading counts toward each new value */
                property real shown: modelData.t > 0 ? modelData.t : 0
                Behavior on shown { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 16
                    Ring {
                        implicitWidth: 92; implicitHeight: 92; thickness: 8; labelSize: 21
                        value: tempTile.shown / 100
                        color: theme.tempColor(modelData.t)
                        label: modelData.t > 0 ? Math.round(tempTile.shown) + "°" : "—"
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            spacing: 7
                            Icon { path: modelData.icon; size: 15; color: theme.text2 }
                            Text { text: modelData.label; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                        }
                        Text { Layout.fillWidth: true; text: modelData.name !== "" ? modelData.name : "Temperature"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium; elide: Text.ElideRight; wrapMode: Text.WordWrap; maximumLineCount: 2 }
                        Text {
                            text: modelData.t <= 0 ? "No reading yet" : modelData.t >= 80 ? "Running hot" : modelData.t >= 65 ? "Warm" : "Cool"
                            color: theme.tempColor(modelData.t); font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold
                        }
                    }
                }
            }
        }

        /* Fans */
        Tile {
            order: 4
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 150
            interactive: true
            onClicked: root.go("fans")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    Icon { path: icons.fan; size: 15; color: theme.text2 }
                    Text { text: "FANS"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Bold; font.letterSpacing: 1.2; Layout.fillWidth: true }
                    Text {
                        text: app.fans.length > 0 ? page.spinning + " of " + app.fans.length + " spinning" : ""
                        color: theme.muted; font.family: theme.body; font.pixelSize: 12
                    }
                }
                RowLayout {
                    spacing: 10
                    Repeater {
                        model: app.fans.slice(0, 4)
                        SpinningFan { size: 46; rpm: modelData.rpm; color: modelData.gpu ? "#4ADE80" : (modelData.pump ? "#22D3EE" : theme.soft) }
                    }
                    Text { visible: app.fans.length === 0; text: "Fan control isn't running"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                }
                Text {
                    text: !app.fansEnabled ? "Motherboard in charge" : (app.fanPreset.charAt(0).toUpperCase() + app.fanPreset.slice(1)) + " preset"
                    color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold
                }
            }
        }

        /* Devices */
        Tile {
            order: 5
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 150
            interactive: true
            onClicked: root.go("devices")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    Icon { path: icons.devices; size: 15; color: theme.text2 }
                    Text { text: "DEVICES"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Bold; font.letterSpacing: 1.2; Layout.fillWidth: true }
                    Text { text: app.deviceCount; color: theme.text; font.family: theme.display; font.pixelSize: 18; font.weight: Font.Bold }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    clip: true
                    spacing: 6
                    Repeater {
                        model: app.devices
                        Rectangle {
                            width: 34; height: 34; radius: 10
                            color: theme.tint(0.08)
                            border.color: theme.tint(0.18)
                            DeviceIcon { anchors.centerIn: parent; kind: modelData.kind; size: 20; color: Qt.lighter(theme.soft, 1.25) }
                            ToolTip.visible: dm.containsMouse
                            ToolTip.text: modelData.name
                            ToolTip.delay: 250
                            MouseArea { id: dm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.openDevice(modelData.index) }
                        }
                    }
                }
                Text {
                    text: app.scanning ? "Scanning…" : (app.deviceCount > 0 ? "All responding" : "None found yet")
                    color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold
                }
            }
        }
    }
}
