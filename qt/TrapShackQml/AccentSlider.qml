import QtQuick
import QtQuick.Controls.Basic

/* Slim slider; reports while dragging through moved2() */
Slider {
    id: control
    from: 0; to: 100; stepSize: 1
    implicitHeight: 24
    signal moved2(int value)
    onMoved: moved2(Math.round(value))
    opacity: enabled ? 1 : 0.4

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth; height: 4; radius: 2
        color: Qt.rgba(1, 1, 1, 0.09)
        Rectangle {
            width: control.visualPosition * parent.width; height: parent.height; radius: 2
            color: theme.accent
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: 16; height: 16; radius: 8
        color: "#FFFFFF"
        border.color: Qt.rgba(0, 0, 0, 0.25)
        scale: control.pressed || control.hovered ? 1.12 : 1.0
        Behavior on scale { NumberAnimation { duration: 100 } }
        Rectangle { anchors.centerIn: parent; width: 6; height: 6; radius: 3; color: theme.accent }
    }
}
