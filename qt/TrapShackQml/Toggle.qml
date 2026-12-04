import QtQuick

Rectangle {
    id: toggle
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
}
