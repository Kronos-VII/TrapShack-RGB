import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The dock: what's playing, brightness and power */
Card {
    implicitHeight: 70
    radius: 20
    color: theme.panel

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12; anchors.rightMargin: 14
        spacing: 14

        Rectangle {
            Layout.preferredWidth: 92; Layout.preferredHeight: 46
            radius: 13; color: "#000000"
            border.color: theme.line
            EffectPreview {
                anchors.fill: parent; anchors.margins: 1
                effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness : 0
                speed: app.speed; radius: 12; animate: true
            }
        }
        ColumnLayout {
            spacing: 2
            Layout.preferredWidth: 280
            RowLayout {
                spacing: 8
                Text { text: "NOW PLAYING"; color: theme.muted; font.family: theme.body; font.pixelSize: 9.5; font.weight: Font.Bold; font.letterSpacing: 1.6 }
                Rectangle { width: 5; height: 5; radius: 2.5; color: app.isOn ? "#4ADE80" : theme.muted }
            }
            Text { Layout.fillWidth: true; text: app.lookTitle; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold; elide: Text.ElideRight }
        }
        Item { Layout.fillWidth: true }
        Icon { path: icons.sun; size: 17; color: theme.text2 }
        AccentSlider {
            Layout.preferredWidth: 200
            value: app.brightness
            enabled: app.isOn
            onMoved2: (v) => app.setBrightness(v)
        }
        Text { text: app.brightness + "%"; color: theme.text2; font.family: theme.body; font.pixelSize: 12.5; font.features: { "tnum": 1 }; Layout.preferredWidth: 38 }
        Rectangle {
            width: 42; height: 42; radius: 21
            color: app.isOn ? theme.tint(0.16) : Qt.rgba(1, 1, 1, 0.05)
            border.color: app.isOn ? theme.tint(0.5) : theme.line
            Behavior on color { ColorAnimation { duration: 150 } }
            Icon { anchors.centerIn: parent; path: icons.power; size: 18; stroke: 2.2; color: app.isOn ? theme.accent : theme.text2 }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.power() }
        }
    }
}
