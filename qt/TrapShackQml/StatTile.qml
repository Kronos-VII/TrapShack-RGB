import QtQuick
import QtQuick.Layouts

Card {
    id: tile
    property string title
    property string detail
    property real value
    property string label
    property color ringColor: theme.accent
    property string icon
    Layout.fillWidth: true
    implicitHeight: 112

    RowLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 16
        Ring { value: tile.value; label: tile.label; color: tile.ringColor; implicitWidth: 74; implicitHeight: 74; labelSize: 16 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                spacing: 7
                Icon { path: tile.icon; size: 15; color: theme.text2 }
                Text { text: tile.title; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.letterSpacing: 0.8 }
            }
            Text { Layout.fillWidth: true; text: tile.detail; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.Medium; elide: Text.ElideRight }
        }
    }
}
