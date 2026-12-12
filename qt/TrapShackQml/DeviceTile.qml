import QtQuick
import QtQuick.Layouts

/* A clean device box: accent-tinted icon box, name, type */
Rectangle {
    id: tile

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: app.openDevice(tile.device.index)
    Keys.onReturnPressed: app.openDevice(tile.device.index)
    Keys.onEnterPressed: app.openDevice(tile.device.index)
    Accessible.role: Accessible.Button
    Accessible.name: tile.device ? tile.device.name : ""
    Accessible.onPressAction: app.openDevice(tile.device.index)
    property var device
    property bool compact: false
    implicitHeight: compact ? 76 : 96
    radius: 18

    /* Lifts a touch on hover and eases in on arrival */
    transform: Translate { y: (mouse.containsMouse ? -2 : 0) + arrive.y; Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } } }
    Item { id: arrive; visible: false; y: 10 }
    opacity: 0
    ParallelAnimation {
        running: true
        NumberAnimation { target: arrive.parent; property: "opacity"; from: 0; to: 1; duration: 260; easing.type: Easing.OutCubic }
        NumberAnimation { target: arrive; property: "y"; from: 10; to: 0; duration: 320; easing.type: Easing.OutCubic }
    }
    color: mouse.containsMouse ? theme.cardHi : theme.card
    border.color: mouse.containsMouse ? theme.lineHi : theme.line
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
                GradientStop { position: 0; color: theme.tint(0.17) }
                GradientStop { position: 1; color: theme.tint(0.05) }
            }
            border.color: theme.tint(0.22)
            DeviceIcon { anchors.centerIn: parent; kind: tile.device.kind; size: tile.compact ? 24 : 30; color: Qt.lighter(theme.soft, 1.25) }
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
    FocusRing { round: 18 }
}
