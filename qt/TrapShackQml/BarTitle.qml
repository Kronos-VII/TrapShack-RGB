import QtQuick

/* The name of a part of the bar at the foot of a page */
Row {
    property alias icon: sign.path
    property alias text: words.text
    spacing: px(18)
    Icon { id: sign; anchors.verticalCenter: parent.verticalCenter; size: px(32); stroke: 1.5; color: theme.text }
    Text { id: words; anchors.verticalCenter: parent.verticalCenter; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
}
