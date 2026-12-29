import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* A focused panel over the app with the page dimmed behind it.
   Put content in it; close(), Escape or a click outside dismisses it */
FocusScope {
    id: sheet
    property string title
    property string subtitle: ""
    property real panelWidth: px(589)
    default property alias content: body.data
    signal opened()
    signal closed()
    anchors.fill: parent
    visible: opacity > 0
    opacity: 0
    z: 100

    property bool shown: false          /* at once, while opacity still fades */
    function open() { shown = true; opacity = 1; opened() }
    function close() { shown = false; opacity = 0; closed() }
    HoldKeys { on: sheet.shown }
    Keys.onEscapePressed: close()
    Behavior on opacity { NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.02, 0.03, 0.72)
        MouseArea { anchors.fill: parent; onClicked: sheet.close() }
    }

    Card {
        id: panel
        anchors.centerIn: parent
        width: sheet.panelWidth
        height: col.implicitHeight + px(61)
        look: SurfaceArt.Panel
        scale: 0.96 + 0.04 * sheet.opacity
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: col
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
            anchors.margins: px(31)
            spacing: px(20)
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: px(5)
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: sheet.title; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontValue; font.weight: Font.Bold }
                    Text { visible: sheet.subtitle !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: sheet.subtitle; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; lineHeight: 1.2 }
                }
                Btn { Layout.alignment: Qt.AlignTop; icon: icons.close; variant: "ghost"; tip: "Close"; onClicked: sheet.close() }
            }
            ColumnLayout { id: body; Layout.fillWidth: true; spacing: px(18) }
        }
    }
}
