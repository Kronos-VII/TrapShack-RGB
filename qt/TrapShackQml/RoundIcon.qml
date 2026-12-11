import QtQuick
import QtQuick.Controls.Basic

/* Small round icon button (carousel arrows and similar) */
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
    property string tip: ""
    signal clicked()
    width: 32; height: 32; radius: 16
    opacity: enabled ? 1 : 0.35
    color: m.containsMouse && enabled ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.045)
    border.color: Qt.rgba(1, 1, 1, 0.08)
    Behavior on opacity { NumberAnimation { duration: 150 } }
    Icon { anchors.centerIn: parent; path: btn.icon; size: 14; stroke: 2.2; color: theme.text }
    ToolTip.visible: tip !== "" && m.containsMouse
    ToolTip.text: tip
    ToolTip.delay: 400
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; enabled: btn.enabled; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    FocusRing { round: 16 }
}
