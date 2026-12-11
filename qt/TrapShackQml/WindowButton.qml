import QtQuick
import QtQuick.Controls.Basic

Rectangle {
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
    property bool danger: false
    property bool forcedHover: false
    property string tip: ""
    readonly property bool hot: m.containsMouse || forcedHover
    signal clicked()
    width: 46; height: 40
    color: hot ? (danger ? "#C42B1C" : Qt.rgba(1, 1, 1, 0.07)) : "transparent"
    Behavior on color { ColorAnimation { duration: 90 } }
    Icon { anchors.centerIn: parent; path: btn.icon; size: 14; stroke: 1.3; color: btn.hot && btn.danger ? "#FFFFFF" : theme.text2 }
    ToolTip.visible: tip !== "" && m.containsMouse
    ToolTip.text: tip
    ToolTip.delay: 600
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; onClicked: btn.clicked() }
    FocusRing { round: 0 }
}
