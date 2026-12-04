import QtQuick
import QtQuick.Layouts

/* A clean device box: accent-tinted icon box, name, type */
Rectangle {
    id: tile
    property var device
    property bool compact: false
    implicitHeight: compact ? 76 : 96
    radius: 16
    color: mouse.containsMouse ? theme.cardHi : theme.card
    border.color: mouse.containsMouse ? theme.tint(0.45) : theme.line
    Behavior on border.color { ColorAnimation { duration: 140 } }
    Behavior on color { ColorAnimation { duration: 140 } }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 14
        Rectangle {
            Layout.preferredWidth: tile.compact ? 46 : 62
            Layout.preferredHeight: Layout.preferredWidth
            radius: 14
            gradient: Gradient {
                GradientStop { position: 0; color: theme.tint(0.30) }
                GradientStop { position: 1; color: theme.tint(0.10) }
            }
            border.color: theme.tint(0.40)
            Icon { anchors.centerIn: parent; path: icons.device(tile.device.kind); size: tile.compact ? 22 : 28; stroke: 1.7; color: Qt.lighter(theme.accent, 1.35) }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            Text { Layout.fillWidth: true; text: tile.device.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Text { Layout.fillWidth: true; text: tile.device.type + (tile.device.leds > 0 ? "  ·  " + tile.device.leds + " LEDs" : ""); color: theme.text2; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
        }
        Icon { visible: !tile.compact; path: "M9 6l6 6-6 6"; size: 16; stroke: 2; color: mouse.containsMouse ? theme.accent : theme.muted }
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.openDevice(tile.device.index) }
}
