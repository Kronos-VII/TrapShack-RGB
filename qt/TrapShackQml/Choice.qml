import QtQuick
import TrapShack 1.0

/* One of a few choices side by side; the one in use is lit */
Item {
    id: choice
    property string text
    property string icon: ""        /* instead of words; name says what it is */
    property string name: text
    property string tip: ""
    property bool on: false
    signal clicked()
    implicitHeight: 40
    implicitWidth: words.implicitWidth + 32
    opacity: enabled ? 1 : 0.4
    Surface { look: choice.on ? SurfaceArt.Active : SurfaceArt.Button; hovered: cm.containsMouse }
    Text { id: words; anchors.centerIn: parent; text: choice.text; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; opacity: choice.on || cm.containsMouse ? 1 : 0.86 }
    Icon { visible: choice.icon !== ""; anchors.centerIn: parent; path: choice.icon; size: 20; stroke: 1.8; color: theme.text }
    Clickable { id: cm; name: choice.name; round: theme.r; anchors.fill: parent; onClicked: choice.clicked() }
    Tip { visible: choice.tip !== "" && cm.containsMouse; text: choice.tip; width: 260; delay: 500 }
}
