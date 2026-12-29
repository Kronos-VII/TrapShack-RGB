import QtQuick
import QtQuick.Layouts

/* A calm empty state: icon, one line of title, one of help, and
   optionally one clear action, with another beside it */
Card {
    id: empty
    property string icon
    property string title
    property string text
    property string action: ""
    property string second: ""
    signal acted()
    signal secondActed()
    Layout.fillWidth: true
    implicitHeight: col.implicitHeight + px(82)

    ColumnLayout {
        id: col
        anchors.centerIn: parent
        width: Math.min(parent.width - px(61), px(589))
        spacing: px(13)
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: px(82); height: px(82); radius: px(41)
            color: "transparent"; border.color: theme.line
            Icon { anchors.centerIn: parent; path: empty.icon; size: px(36); stroke: 1.7; color: theme.text2 }
        }
        Text { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: px(8); text: empty.title; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontHead; font.weight: Font.Bold }
        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: empty.text; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; lineHeight: 1.2 }
        RowLayout {
            visible: empty.action !== ""
            Layout.alignment: Qt.AlignHCenter; Layout.topMargin: px(10)
            spacing: px(12)
            Btn { text: empty.action; variant: "primary"; onClicked: empty.acted() }
            Btn { visible: empty.second !== ""; text: empty.second; onClicked: empty.secondActed() }
        }
    }
}
