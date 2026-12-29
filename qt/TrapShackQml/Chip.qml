import QtQuick

Rectangle {
    property string text
    property bool accent: false
    implicitHeight: px(28)
    implicitWidth: label.implicitWidth + px(18)
    radius: theme.rSmall
    color: "transparent"
    border.color: theme.lineHi
    Text {
        id: label
        anchors.centerIn: parent
        text: parent.text
        color: parent.accent ? theme.text : theme.text2
        font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.Medium; font.capitalization: Font.AllUppercase; font.letterSpacing: 0.5
    }
}
