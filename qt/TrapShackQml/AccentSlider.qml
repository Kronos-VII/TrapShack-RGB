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

    background: Track {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth; height: px(7)
        part: control.visualPosition
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: px(20); height: px(20); radius: px(10)
        color: "#FFFFFF"
        scale: control.pressed || control.hovered ? 1.1 : 1.0
        Behavior on scale { NumberAnimation { duration: theme.quick } }
        Rectangle { z: -1; anchors.centerIn: parent; width: px(36); height: px(36); radius: px(18); color: theme.tint(control.pressed ? 0.28 : 0.16); visible: control.pressed || control.hovered }
        Rectangle { visible: control.visualFocus; anchors.centerIn: parent; width: px(32); height: width; radius: width / 2; color: "transparent"; border.width: 2; border.color: theme.text }
    }
}
