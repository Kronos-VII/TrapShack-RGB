import QtQuick
import TrapShack 1.0

Item {
    id: toggle
    /* Read out by screen readers: the title of the row it sits in, unless given */
    property string name: {
        for(var p = parent; p; p = p.parent)
            if(typeof p.title === "string" && p.title !== "") return p.title
        return ""
    }

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: toggle.toggled(!toggle.checked)
    Keys.onReturnPressed: toggle.toggled(!toggle.checked)
    Keys.onEnterPressed: toggle.toggled(!toggle.checked)
    Accessible.role: Accessible.CheckBox
    Accessible.name: toggle.name
    Accessible.onPressAction: toggle.toggled(!toggle.checked)
    Accessible.checkable: true
    Accessible.checked: toggle.checked
    property bool checked: false
    signal toggled(bool on)
    implicitWidth: px(56); implicitHeight: px(31)
    width: implicitWidth; height: implicitHeight

    Surface { look: toggle.checked ? SurfaceArt.Bright : SurfaceArt.Button; radius: px(15); hovered: area.containsMouse }
    Rectangle { visible: toggle.checked; anchors.fill: parent; radius: px(15); color: theme.tint(0.45) }
    Rectangle {
        width: px(23); height: px(23); radius: px(12); y: px(4)
        x: toggle.checked ? toggle.width - width - px(4) : px(4)
        color: toggle.checked ? "#FFFFFF" : theme.text2
        Behavior on x { NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: toggle.toggled(!toggle.checked) }
    FocusRing { round: px(15) }
}
