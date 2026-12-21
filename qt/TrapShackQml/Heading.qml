import QtQuick

/* The name of a panel */
Row {
    property alias text: words.text
    spacing: 8
    Accessible.role: Accessible.Heading
    Accessible.name: text
    Slashes { size: 11; visible: words.text !== ""; anchors.verticalCenter: parent.verticalCenter }
    Text { id: words; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold }
}
