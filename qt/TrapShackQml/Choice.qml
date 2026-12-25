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
    property real size: px(18)
    readonly property real base: face.implicitWidth     /* what is in it, without the room round it */
    readonly property bool hovered: cm.containsMouse
    signal clicked()
    implicitHeight: px(42)
    implicitWidth: face.implicitWidth + px(36)
    opacity: enabled ? 1 : 0.4
    Surface { look: choice.on ? SurfaceArt.Bright : SurfaceArt.Button; hovered: choice.hovered; pressed: cm.pressed }
    Row {
        id: face
        anchors.centerIn: parent
        spacing: px(11)
        opacity: choice.on || choice.hovered ? 1 : 0.94
        Icon { visible: choice.icon !== ""; anchors.verticalCenter: parent.verticalCenter; path: choice.icon; size: choice.text === "" ? px(27) : px(26); stroke: 1.6; color: theme.text }
        Text { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: choice.text; color: theme.text; font.family: theme.body; font.pixelSize: choice.size - px(0.5); font.weight: Font.DemiBold; font.letterSpacing: -0.2 }
    }
    Clickable { id: cm; name: choice.name; round: theme.r; anchors.fill: parent; onClicked: choice.clicked() }
    Tip { visible: choice.tip !== "" && cm.containsMouse; text: choice.tip; width: px(333); delay: 500 }
}
