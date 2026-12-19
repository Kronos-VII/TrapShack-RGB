import QtQuick

Rectangle {
    property string text
    property bool accent: false
    implicitHeight: 22
    implicitWidth: label.implicitWidth + 14
    radius: theme.rSmall
    color: "transparent"
    border.color: theme.lineHi
    Text {
        id: label
        anchors.centerIn: parent
        text: parent.text
        color: parent.accent ? theme.text : theme.text2
        font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium; font.capitalization: Font.AllUppercase; font.letterSpacing: 0.5
    }
}
