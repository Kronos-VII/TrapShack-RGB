import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* A small glass status chip: optional accent dot, or a spinning fan */
Rectangle {
    id: chip
    property string text
    property bool dot: false
    property color tone: theme.text
    property real fanRpm: 0
    signal clicked()
    implicitHeight: 32
    implicitWidth: row.implicitWidth + 26
    radius: 16
    color: cm.containsMouse ? Qt.rgba(1, 1, 1, 0.075) : Qt.rgba(1, 1, 1, 0.045)
    border.color: Qt.rgba(1, 1, 1, 0.08)

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Rectangle { visible: chip.dot; width: 7; height: 7; radius: 3.5; color: theme.accent }
        FanRotor { visible: chip.fanRpm > 0; width: 16; height: 16; rpm: chip.fanRpm; color: theme.soft; blades: 7 }
        Text { text: chip.text; color: chip.tone; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
    }
    MouseArea { id: cm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: chip.clicked() }
}
