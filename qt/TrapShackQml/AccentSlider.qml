import QtQuick
import QtQuick.Controls.Basic

/* Slim slider; reports while dragging through moved2() */
Slider {
    id: control
    from: 0; to: 100; stepSize: 1
    implicitHeight: px(31)
    signal moved2(int value)
    onMoved: moved2(Math.round(value))
    opacity: enabled ? 1 : 0.4

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth; height: px(5); radius: 2
        color: theme.lineHi
        Rectangle {
            width: Math.max(parent.radius * 2, control.visualPosition * parent.width); height: parent.height; radius: 2
            color: theme.accent
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: px(20); height: px(20); radius: px(10)
        color: "#FFFFFF"
        border.color: theme.accent; border.width: 2
        scale: control.pressed || control.hovered ? 1.1 : 1.0
        Behavior on scale { NumberAnimation { duration: theme.quick } }
        Rectangle { z: -1; anchors.centerIn: parent; width: px(36); height: px(36); radius: px(18); color: theme.tint(control.pressed ? 0.28 : 0.16); visible: control.pressed || control.hovered || control.activeFocus }
    }
}
