import QtQuick

Rectangle {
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
    width: 40; height: 22; radius: 11
    color: checked ? theme.accent : theme.bg2
    border.color: checked ? "transparent" : theme.lineHi
    Behavior on color { ColorAnimation { duration: 100 } }
    Rectangle {
        width: 16; height: 16; radius: 8; y: 3
        x: toggle.checked ? toggle.width - width - 3 : 3
        color: toggle.checked ? "#FFFFFF" : theme.text2
        Behavior on x { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: toggle.toggled(!toggle.checked) }
    FocusRing { round: 11 }
}
