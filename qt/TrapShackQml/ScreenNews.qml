import QtQuick

/* Whether the screen shows what is drawn here, or what it is waiting for */
Item {
    id: line
    property var desk
    implicitHeight: words.implicitHeight
    Rectangle { visible: line.desk.shown; x: words.x - width - px(9); anchors.verticalCenter: parent.verticalCenter; width: px(10); height: width; radius: width / 2; color: theme.good }
    Text { id: words; anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(implicitWidth, line.width - px(40)); elide: Text.ElideRight; text: line.desk.news; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
}
