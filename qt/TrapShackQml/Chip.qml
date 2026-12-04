import QtQuick

Rectangle {
    property string text
    property bool accent: false
    implicitHeight: 24
    implicitWidth: label.implicitWidth + 18
    radius: 12
    color: accent ? theme.tint(0.14) : Qt.rgba(1, 1, 1, 0.06)
    border.color: accent ? theme.tint(0.3) : theme.line
    Text {
        id: label
        anchors.centerIn: parent
        text: parent.text
        color: parent.accent ? Qt.lighter(theme.soft, 1.3) : theme.text2
        font.family: theme.body; font.pixelSize: 11; font.weight: Font.DemiBold
    }
}
