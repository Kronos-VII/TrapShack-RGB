import QtQuick

/* A click area that also works from the keyboard: Tab reaches it, Space or
   Enter presses it, a ring shows where you are, and it has a name for
   screen readers. Use it in place of a MouseArea that does one thing */
Item {
    id: c
    property string name: ""
    property real round: px(15)
    property alias containsMouse: m.containsMouse
    property alias pressed: m.pressed
    property alias cursorShape: m.cursorShape
    signal clicked()

    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: c.clicked()
    Keys.onReturnPressed: c.clicked()
    Keys.onEnterPressed: c.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: c.name
    Accessible.onPressAction: c.clicked()

    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onPressed: root.leaveField(); onClicked: c.clicked() }
    FocusRing { round: c.round }
}
