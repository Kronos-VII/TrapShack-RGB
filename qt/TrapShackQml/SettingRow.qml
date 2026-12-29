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
    implicitHeight: Math.max(texts.implicitHeight, slot.implicitHeight) + px(26)

    RowLayout {
        anchors.fill: parent
        anchors.topMargin: px(12.5); anchors.bottomMargin: px(12.5)
        spacing: px(31)
        ColumnLayout {
            id: texts
            Layout.fillWidth: true
            spacing: 2
            Text { Layout.fillWidth: true; text: row.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold; wrapMode: Text.WordWrap }
            Text { visible: row.text !== ""; Layout.fillWidth: true; text: row.text; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; wrapMode: Text.WordWrap }
        }
        RowLayout { id: slot; Layout.alignment: Qt.AlignVCenter; spacing: px(10) }
    }
    Rectangle { visible: row.divider; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.line }
}
