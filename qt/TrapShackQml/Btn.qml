import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Item {
    id: btn
    property string text
    property string icon: ""
    property string variant: "secondary"   // primary | secondary | ghost | danger
    property string tip: ""                 // shown on hover; also the name read out for icon-only buttons
    property real iconSize: text === "" ? px(27) : px(20)
    readonly property bool hovered: mouse.containsMouse
    signal clicked()

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: btn.clicked()
    Keys.onReturnPressed: btn.clicked()
    Keys.onEnterPressed: btn.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: btn.text !== "" ? btn.text : btn.tip
    Accessible.onPressAction: btn.clicked()

    Tip { visible: btn.tip !== "" && mouse.containsMouse; text: btn.tip; delay: 400 }

    readonly property bool bright: (0.2126 * theme.accent.r + 0.7152 * theme.accent.g + 0.0722 * theme.accent.b) > 0.6
    readonly property color ink: variant === "primary" ? (bright ? "#0A0A0E" : "#FFFFFF")
                               : variant === "danger"  ? theme.bad
                               : variant === "ghost"   ? (mouse.containsMouse ? theme.text : theme.text2)
                               : theme.text

    implicitHeight: px(46)
    opacity: enabled ? 1 : 0.4
    implicitWidth: row.implicitWidth + (btn.text === "" ? px(26) : px(41))

    Surface { visible: btn.variant === "primary" || btn.variant === "secondary"; look: btn.variant === "primary" ? SurfaceArt.Bright : SurfaceArt.Button; hovered: mouse.containsMouse; pressed: mouse.pressed }
    Rectangle {
        visible: btn.variant === "ghost" || btn.variant === "danger"
        anchors.fill: parent; radius: theme.r
        color: btn.variant === "danger" ? Qt.alpha(theme.bad, mouse.pressed ? 0.22 : mouse.containsMouse ? 0.15 : 0.08) : mouse.pressed ? theme.hover : mouse.containsMouse ? theme.lift : "transparent"
        Behavior on color { ColorAnimation { duration: theme.quick } }
        border.color: btn.variant === "danger" ? Qt.alpha(theme.bad, 0.28) : "transparent"
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: px(10)
        Icon { visible: btn.icon !== ""; path: btn.icon; size: btn.iconSize; stroke: btn.iconSize > px(20) ? 1.6 : 2; color: btn.ink }
        Text {
            visible: btn.text !== ""
            text: btn.text
            color: btn.ink
            font.family: theme.body; font.pixelSize: px(18); font.weight: Font.DemiBold
        }
    }

    FocusRing { round: theme.r }

    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onPressed: root.leaveField(); onClicked: btn.clicked() }
}
