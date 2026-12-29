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
    Accessible.name: btn.name
    Accessible.onPressAction: btn.clicked()
    property string icon
    property bool danger: false
    property bool forcedHover: false
    property string tip: ""
    property string name: tip
    readonly property bool hot: m.containsMouse || forcedHover
    signal clicked()
    implicitWidth: px(50); implicitHeight: px(47)
    color: hot ? (danger ? "#C42B1C" : Qt.rgba(1, 1, 1, 0.07)) : "transparent"
    Behavior on color { ColorAnimation { duration: theme.quick } }
    Icon { anchors.centerIn: parent; path: btn.icon; size: px(24); stroke: 1.8; color: theme.text }
    Tip { visible: tip !== "" && m.containsMouse; text: tip; delay: 600 }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; onClicked: btn.clicked() }
    FocusRing { round: 0 }
}
