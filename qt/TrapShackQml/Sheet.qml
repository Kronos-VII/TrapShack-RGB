import QtQuick
import QtQuick.Layouts

/* A focused panel over the app with the page dimmed behind it.
   Put content in it; close() or a click outside dismisses it */
Item {
    id: sheet
    property string title
    property string subtitle: ""
    property real panelWidth: 460
    default property alias content: body.data
    signal closed()
    anchors.fill: parent
    visible: opacity > 0
    opacity: 0
    z: 100

    function open() { opacity = 1 }
    function close() { opacity = 0; closed() }
    Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.02, 0.03, 0.72)
        MouseArea { anchors.fill: parent; onClicked: sheet.close() }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: sheet.panelWidth
        height: col.implicitHeight + 48
        radius: theme.rHero
        color: "#121217"
        border.color: theme.lineHi
        scale: 0.96 + 0.04 * sheet.opacity
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: col
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
            anchors.margins: 24
            spacing: 16
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text { text: sheet.title; color: theme.text; font.family: theme.display; font.pixelSize: 22; font.weight: Font.Bold }
                    Text { visible: sheet.subtitle !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: sheet.subtitle; color: theme.text2; font.family: theme.body; font.pixelSize: 13; lineHeight: 1.2 }
                }
                RoundIcon { Layout.alignment: Qt.AlignTop; icon: "M7 7l10 10M17 7L7 17"; tip: "Close"; onClicked: sheet.close() }
            }
            ColumnLayout { id: body; Layout.fillWidth: true; spacing: 14 }
        }
    }
}
