import QtQuick
import QtQuick.Layouts

/* Page title, subtitle and right-aligned actions: actions: [ ... ] */
RowLayout {
    id: header
    property string title
    property string subtitle
    property alias actions: actionRow.data
    Layout.fillWidth: true
    spacing: 16
    ColumnLayout {
        spacing: 4
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: header.title; color: theme.text; font.family: theme.display; font.pixelSize: 30; font.weight: Font.Bold }
        Text { Layout.fillWidth: true; text: header.subtitle; color: theme.text2; font.family: theme.body; font.pixelSize: 13.5; visible: header.subtitle !== ""; elide: Text.ElideRight }
    }
    RowLayout { id: actionRow; spacing: 10; Layout.alignment: Qt.AlignRight | Qt.AlignVCenter }
}
