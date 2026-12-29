import QtQuick

/* A coloured dot and a word: connected, or what is wrong */
Row {
    property string text: "Connected"
    property color shade: theme.good
    property real most: Infinity         /* the room there is */
    spacing: px(9)
    Rectangle { width: px(14); height: width; radius: width / 2; anchors.verticalCenter: parent.verticalCenter; color: parent.shade }
    Text { width: Math.min(implicitWidth, parent.most - px(23)); elide: Text.ElideRight; text: parent.text; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall }
}
