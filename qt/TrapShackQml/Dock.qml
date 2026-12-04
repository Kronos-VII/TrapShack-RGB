import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* The floating control dock: what's playing, quick colours, brightness, power */
Rectangle {
    id: dock
    implicitHeight: 68
    implicitWidth: row.implicitWidth + 30
    radius: 34
    color: Qt.rgba(0.075, 0.075, 0.095, 0.86)
    border.color: Qt.rgba(1, 1, 1, 0.10)

    /* Soft shadow under the dock, warmed by the light that's playing */
    Rectangle {
        z: -1
        anchors.fill: parent; anchors.margins: -10; anchors.topMargin: 4
        radius: parent.radius + 10
        color: Qt.rgba(0, 0, 0, 0.32)
    }
    Rectangle {
        z: -2
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.bottom
        width: parent.width * 0.7; height: 30; radius: 15
        color: Qt.rgba(app.color.r, app.color.g, app.color.b, app.isOn ? 0.10 : 0)
        Behavior on color { ColorAnimation { duration: 300 } }
    }
    GlassSheen { }

    RowLayout {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left; anchors.leftMargin: 12
        spacing: 16

        EffectFrame {
            Layout.preferredWidth: 44; Layout.preferredHeight: 44
            radius: 22
            effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness : 0
            speed: app.speed; animate: true
        }
        ColumnLayout {
            spacing: 0
            Layout.preferredWidth: 150
            Text { text: "NOW PLAYING"; color: theme.muted; font.family: theme.body; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 1.6 }
            Text { Layout.fillWidth: true; text: app.lookTitle; color: theme.text; font.family: theme.display; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
        }

        Rectangle { width: 1; height: 30; color: Qt.rgba(1, 1, 1, 0.10) }

        Row {
            spacing: 0
            Repeater {
                model: app.quickColors.slice(0, 8)
                ColorDot { swatch: modelData.color; size: 22 }
            }
        }

        Rectangle { width: 1; height: 30; color: Qt.rgba(1, 1, 1, 0.10) }

        Icon { path: icons.sun; size: 17; color: theme.text2 }
        AccentSlider {
            Layout.preferredWidth: 200
            value: app.brightness
            enabled: app.isOn
            onMoved2: (v) => app.setBrightness(v)
        }
        Text { text: app.brightness + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }; Layout.preferredWidth: 34 }

        Item {
            Layout.preferredWidth: 46; Layout.preferredHeight: 46
            /* A soft halo when the lights are on */
            Rectangle {
                anchors.centerIn: parent
                width: 60; height: 60; radius: 30
                color: theme.tint(app.isOn ? 0.20 : 0)
                Behavior on color { ColorAnimation { duration: 200 } }
            }
            /* A ripple goes out when the lights switch */
            Rectangle {
                id: ripple
                anchors.centerIn: parent
                width: 46; height: 46; radius: 23
                color: "transparent"
                border.color: theme.accent; border.width: 2
                opacity: 0
                ParallelAnimation {
                    id: rippleAnim
                    NumberAnimation { target: ripple; property: "scale"; from: 1; to: 2.1; duration: 650; easing.type: Easing.OutCubic }
                    NumberAnimation { target: ripple; property: "opacity"; from: 0.8; to: 0; duration: 650; easing.type: Easing.OutCubic }
                }
                Connections {
                    target: app
                    property bool was: app.isOn
                    function onLookChanged() { if(app.isOn !== was) { was = app.isOn; rippleAnim.restart() } }
                }
            }
            Rectangle {
                anchors.fill: parent; radius: 23
                color: app.isOn ? theme.accent : Qt.rgba(1, 1, 1, 0.07)
                border.color: app.isOn ? "transparent" : theme.line
                Behavior on color { ColorAnimation { duration: 200 } }
                Icon { anchors.centerIn: parent; path: icons.power; size: 19; stroke: 2.2; color: "#FFFFFF" }
                MouseArea { id: pw; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.power() }
                ToolTip.visible: pw.containsMouse
                ToolTip.text: app.isOn ? "Turn the lights off" : "Turn the lights on"
                ToolTip.delay: 400
            }
        }
    }
}
