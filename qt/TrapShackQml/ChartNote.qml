import QtQuick

/* Why a chart can't be used now, in a box over it so that its lines don't run through the words */
Rectangle {
    id: note
    property alias text: words.text
    property real most: 0               /* the room there is */
    width: words.width + px(32); height: words.height + px(20)
    radius: theme.rSmall; color: theme.bg2; border.color: theme.lineHi
    Text {
        id: words
        anchors.centerIn: parent; width: Math.min(implicitWidth, note.most - px(32))
        horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
        color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium
    }
}
