import QtQuick
import QtQuick.Layouts

RowLayout {
    property string title
    property string subtitle
    default property alias actions: actionRow.data
    Layout.fillWidth: true
    spacing: 16
    ColumnLayout {
        spacing: 4
        Layout.fillWidth: true
        Text { text: title; color: theme.text; font.family: theme.display; font.pixelSize: 32; font.weight: Font.Bold }
        Text { text: subtitle; color: theme.text2; font.family: theme.body; font.pixelSize: 14; visible: subtitle !== "" }
    }
    RowLayout { id: actionRow; spacing: 10 }
}
