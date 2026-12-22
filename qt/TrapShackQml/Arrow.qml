import QtQuick
import QtQuick.Controls.Basic

/* The arrows of a carousel */
Item {
    id: btn

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: btn.clicked()
    Keys.onReturnPressed: btn.clicked()
    Keys.onEnterPressed: btn.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: btn.tip
    Accessible.onPressAction: btn.clicked()
    property string icon
    property string tip: ""
    signal clicked()
    implicitWidth: px(46); implicitHeight: px(56)
    opacity: enabled ? 1 : 0.35
    Icon { anchors.centerIn: parent; path: btn.icon; size: px(28); stroke: 1.8; color: m.containsMouse ? theme.text : theme.soft }
    Tip { visible: tip !== "" && m.containsMouse; text: tip; delay: 400 }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; enabled: btn.enabled; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    FocusRing { round: theme.r }
}
