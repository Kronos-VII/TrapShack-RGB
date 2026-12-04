import QtQuick
import QtQuick.Layouts

/* A floating glass panel: brand, navigation, and a small live
   system readout at the bottom instead of a plain status box */
Rectangle {
    id: bar
    radius: 24
    color: theme.panel
    border.color: theme.line

    /* Soft top sheen */
    Rectangle {
        x: 24; width: parent.width - 48; height: 1; y: 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0) }
            GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.14) }
            GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        anchors.topMargin: 20
        spacing: 2

        /* Brand */
        RowLayout {
            Layout.leftMargin: 6
            Layout.bottomMargin: 18
            spacing: 11
            Rectangle {
                width: 38; height: 38; radius: 12
                color: Qt.rgba(1, 1, 1, 0.05)
                border.color: theme.line
                Image { anchors.centerIn: parent; width: 30; height: 30; source: "qrc:/images/logo.png"; smooth: true; mipmap: true }
            }
            ColumnLayout {
                spacing: -2
                Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 19; font.weight: Font.Bold }
                Text { text: "RGB CONTROL"; color: theme.muted; font.family: theme.body; font.pixelSize: 9; font.weight: Font.DemiBold; font.letterSpacing: 2.2 }
            }
        }

        NavItem { label: "Home";        icon: icons.home;     page: "home" }
        SectionLabel { text: "LIGHTING" }
        NavItem { label: "Effects";     icon: icons.effects;  page: "effects" }
        NavItem { label: "Colour";      icon: icons.colour;   page: "colour" }
        NavItem { label: "Looks";       icon: icons.looks;    page: "looks" }
        SectionLabel { text: "HARDWARE" }
        NavItem { label: "Devices";     icon: icons.devices;  page: "devices"; badge: app.deviceCount > 0 ? String(app.deviceCount) : "" }
        NavItem { label: "Fan Control"; icon: icons.fan;      page: "fans" }

        Item { Layout.fillHeight: true }

        NavItem { label: "Settings";    icon: icons.settings; page: "settings" }

        /* Live system readout */
        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 10
            implicitHeight: hud.implicitHeight + 28
            radius: 16
            color: Qt.rgba(0, 0, 0, 0.28)
            border.color: theme.line

            ColumnLayout {
                id: hud
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                Repeater {
                    model: [
                        { label: "CPU", t: app.cpuTemp },
                        { label: "GPU", t: app.gpuTemp }
                    ]
                    ColumnLayout {
                        spacing: 5
                        Layout.fillWidth: true
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: modelData.label; color: theme.text2; font.family: theme.body; font.pixelSize: 11; font.weight: Font.DemiBold; font.letterSpacing: 1; Layout.fillWidth: true }
                            Text {
                                text: modelData.t > 0 ? Math.round(modelData.t) + "°C" : "—"
                                color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold
                                font.features: { "tnum": 1 }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true; height: 4; radius: 2
                            color: Qt.rgba(1, 1, 1, 0.07)
                            Rectangle {
                                height: parent.height; radius: 2
                                width: parent.width * Math.max(0.02, Math.min(1, modelData.t / 100))
                                color: theme.tempColor(modelData.t)
                                opacity: 0.85
                                Behavior on width { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }

                RowLayout {
                    spacing: 8
                    Layout.fillWidth: true
                    Rectangle {
                        width: 7; height: 7; radius: 3.5
                        color: app.serviceOn ? "#4ADE80" : "#FBBF24"
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite; running: app.serviceOn
                            NumberAnimation { to: 0.35; duration: 1400; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1.0;  duration: 1400; easing.type: Easing.InOutSine }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: app.serviceOn ? "Running in background" : "Startup restore off"
                        color: theme.text2; font.family: theme.body; font.pixelSize: 11.5; elide: Text.ElideRight
                    }
                }

                Rectangle {
                    visible: app.updateVersion !== ""
                    Layout.fillWidth: true
                    implicitHeight: 30; radius: 9
                    color: updMouse.containsMouse ? theme.tint(0.22) : theme.tint(0.14)
                    border.color: theme.tint(0.35)
                    Text { anchors.centerIn: parent; text: "Update " + app.updateVersion + " ready"; color: theme.text; font.family: theme.body; font.pixelSize: 11.5; font.weight: Font.DemiBold }
                    MouseArea { id: updMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.showUpdate() }
                }
            }
        }
    }
}
