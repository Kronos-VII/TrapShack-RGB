import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

Rectangle {
    implicitHeight: 76
    color: Qt.rgba(0.035, 0.035, 0.05, 0.86)
    Rectangle { width: parent.width; height: 1; color: theme.line }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 28; anchors.rightMargin: 28
        spacing: 16

        EffectPreview {
            Layout.preferredWidth: 96; Layout.preferredHeight: 44
            effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness : 0
            speed: app.speed; radius: 12; animate: true
        }
        ColumnLayout {
            spacing: 1
            Layout.preferredWidth: 260
            Text { text: app.lookTitle; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
            Text { text: app.lookDetail; color: theme.text2; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
        }
        Item { Layout.fillWidth: true }
        Icon { path: icons.sun; size: 18; color: theme.text2 }
        AccentSlider {
            Layout.preferredWidth: 220
            value: app.brightness
            enabled: app.isOn
            onMoved2: (v) => app.setBrightness(v)
        }
        Text { text: app.brightness + "%"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.preferredWidth: 40 }
        Rectangle {
            width: 44; height: 44; radius: 22
            color: app.isOn ? theme.accent : Qt.rgba(1, 1, 1, 0.08)
            border.color: app.isOn ? Qt.lighter(theme.accent, 1.3) : Qt.rgba(1, 1, 1, 0.14)
            Behavior on color { ColorAnimation { duration: 150 } }
            Icon { anchors.centerIn: parent; path: icons.power; size: 20; stroke: 2.2; color: "#FFFFFF" }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.power() }
        }
    }
}
