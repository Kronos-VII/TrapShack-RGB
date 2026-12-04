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

    Timer {
        interval: 100; repeat: true; running: true; triggeredOnStart: true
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
            MouseArea { id: bm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("devices") }
        }
        Item { Layout.fillWidth: true }
        Btn { text: "Rename"; variant: "ghost"; onClicked: app.renameDevice() }
        Btn { text: "Device info"; variant: "ghost"; onClicked: app.deviceInfo() }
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
                    Text { text: "LIVE"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 2; Layout.fillWidth: true }
                    Rectangle { width: 7; height: 7; radius: 3.5; color: theme.accent
                        SequentialAnimation on opacity { loops: Animation.Infinite; running: true
                            NumberAnimation { to: 0.3; duration: 900 } NumberAnimation { to: 1; duration: 900 } } }
                    Text { text: "What it's showing now"; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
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
                        }
                        ZoneLeds { Layout.fillWidth: true; info: modelData; leds: page.leds }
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

                Text { text: "EFFECT"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 2 }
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
                            MouseArea { id: mm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.setDeviceMode(modelData.index) }
                            ToolTip.visible: modelData.flash && mm.containsMouse
                            ToolTip.text: "Saved on the device itself, so it stays on with the PC off"
                            ToolTip.delay: 300
                        }
                    }
                }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.d.modeHint || ""; color: theme.text2; font.family: theme.body; font.pixelSize: 12; lineHeight: 1.2 }

                Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }

                Text { text: "COLOUR"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 2 }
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
                            MouseArea { id: qm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.setDeviceColor(modelData.color) }
                        }
                    }
                }

                ColumnLayout {
                    visible: page.d.hasBrightness === true
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: (page.d.brightness || 0) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold } }
                    AccentSlider { Layout.fillWidth: true; value: page.d.brightness || 0; onMoved2: (v) => app.setDeviceBrightness(v) }
                }
                ColumnLayout {
                    visible: page.d.hasSpeed === true
                    Layout.fillWidth: true
                    spacing: 2
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Speed"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.fillWidth: true }
                        Text { text: (page.d.speed || 0) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold } }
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
}
