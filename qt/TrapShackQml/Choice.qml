import QtQuick
import TrapShack 1.0

/* One of a few choices side by side; the one in use is lit */
Item {
    id: choice
    property string text
    property string icon: ""        /* before the words, or instead of them: name says what it is */
    property string name: text
    property string tip: ""
    property bool on: false
    signal clicked()
    implicitHeight: 36
    implicitWidth: face.implicitWidth + 28
    opacity: enabled ? 1 : 0.4
    Surface { look: choice.on ? SurfaceArt.Active : SurfaceArt.Button; hovered: cm.containsMouse; pressed: cm.pressed }
    Row {
        id: face
        anchors.centerIn: parent
        spacing: 7
        opacity: choice.on || cm.containsMouse ? 1 : 0.86
        Icon { visible: choice.icon !== ""; anchors.verticalCenter: parent.verticalCenter; path: choice.icon; size: choice.text === "" ? 20 : 15; stroke: 1.8; color: theme.text }
        Text { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: choice.text; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
    }
    Clickable { id: cm; name: choice.name; round: theme.r; anchors.fill: parent; onClicked: choice.clicked() }
    Tip { visible: choice.tip !== "" && cm.containsMouse; text: choice.tip; width: 260; delay: 500 }
}
