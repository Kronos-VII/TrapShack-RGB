import QtQuick
import QtQuick.Layouts

/* One setting: what it is, a line on what it does, and its control.
   Put the control inside it */
Item {
    id: row
    property string title
    property string text: ""
    property bool divider: true
    default property alias control: slot.data
    Layout.fillWidth: true
    implicitHeight: Math.max(texts.implicitHeight, slot.implicitHeight) + 28

    RowLayout {
        anchors.fill: parent
        anchors.topMargin: 14; anchors.bottomMargin: 14
        spacing: 24
        ColumnLayout {
            id: texts
            Layout.fillWidth: true
            spacing: 2
            Text { Layout.fillWidth: true; text: row.title; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; wrapMode: Text.WordWrap }
            Text { visible: row.text !== ""; Layout.fillWidth: true; text: row.text; color: theme.text2; font.family: theme.body; font.pixelSize: 14; wrapMode: Text.WordWrap }
        }
        RowLayout { id: slot; Layout.alignment: Qt.AlignVCenter; spacing: 8 }
    }
    Rectangle { visible: row.divider; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.line }
}
