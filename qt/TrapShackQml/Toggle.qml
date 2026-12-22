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
    implicitWidth: 44; implicitHeight: 24
    width: implicitWidth; height: implicitHeight

    Surface { look: toggle.checked ? SurfaceArt.Primary : SurfaceArt.Button; radius: 12; hovered: area.containsMouse }
    Rectangle { visible: toggle.checked; anchors.fill: parent; radius: 12; color: theme.tint(0.45) }
    Rectangle {
        width: 18; height: 18; radius: 9; y: 3
        x: toggle.checked ? toggle.width - width - 3 : 3
        color: toggle.checked ? "#FFFFFF" : theme.text2
        Behavior on x { NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: toggle.toggled(!toggle.checked) }
    FocusRing { round: 12 }
}
