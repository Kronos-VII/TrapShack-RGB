import QtQuick
import QtQuick.Layouts

/* A calm empty state: icon, one line of title, one of help, and
   optionally one clear action */
Card {
    id: empty
    property string icon
    property string title
    property string text
    property string action: ""
    signal acted()
    Layout.fillWidth: true
    implicitHeight: col.implicitHeight + 64

    ColumnLayout {
        id: col
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 460)
        spacing: 10
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 64; height: 64; radius: 32
            color: theme.tint(0.10)
            border.color: theme.tint(0.22)
            Icon { anchors.centerIn: parent; path: empty.icon; size: 28; stroke: 1.7; color: Qt.lighter(theme.soft, 1.3) }
        }
        Text { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6; text: empty.title; color: theme.text; font.family: theme.display; font.pixelSize: 19; font.weight: Font.Bold }
        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: empty.text; color: theme.text2; font.family: theme.body; font.pixelSize: 13; lineHeight: 1.2 }
        Btn { visible: empty.action !== ""; Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 8; text: empty.action; variant: "primary"; onClicked: empty.acted() }
    }
}
