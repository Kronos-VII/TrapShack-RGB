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
    width: 44; height: 24; radius: 12
    color: checked ? theme.accent : Qt.rgba(1, 1, 1, 0.14)
    Behavior on color { ColorAnimation { duration: 140 } }
    Rectangle {
        width: 18; height: 18; radius: 9; y: 3
        x: toggle.checked ? toggle.width - width - 3 : 3
        color: "#FFFFFF"
        Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: toggle.toggled(!toggle.checked) }
    FocusRing { round: 12 }
}
