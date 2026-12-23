import QtQuick

/* The name of a panel: the two strokes, or an icon of its own, before it */
Row {
    property alias text: words.text
    property string icon: ""
    property string aside: ""           /* what of it, lighter, after the name */
    property real size: px(22)
    height: px(30)
    spacing: px(13)
    Accessible.role: Accessible.Heading
    Accessible.name: text
    Slashes { size: px(23); visible: words.text !== "" && icon === ""; anchors.verticalCenter: parent.verticalCenter }
    Icon { visible: icon !== ""; path: icon; size: px(28); stroke: 1.6; color: theme.text; anchors.verticalCenter: parent.verticalCenter }
    Text { id: words; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: -1; color: theme.text; font.family: theme.display; font.pixelSize: parent.size; font.weight: parent.icon === "" ? Font.Bold : Font.DemiBold }
    Text { visible: text !== ""; anchors.baseline: words.baseline; text: parent.aside; color: theme.text; font.family: theme.body; font.pixelSize: parent.size * 0.86 }
}
