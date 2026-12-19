import QtQuick

/* A coloured dot and a word: connected, or what is wrong */
Row {
    property string text: "Connected"
    property color shade: theme.good
    spacing: 8
    Rectangle { width: 9; height: 9; radius: 4.5; anchors.verticalCenter: parent.verticalCenter; color: parent.shade }
    Text { text: parent.text; color: theme.soft; font.family: theme.body; font.pixelSize: 14 }
}
