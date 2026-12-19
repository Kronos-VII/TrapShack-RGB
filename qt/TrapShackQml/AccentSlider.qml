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
        width: control.availableWidth; height: 6; radius: 3
        color: "#23242A"
        Rectangle {
            width: Math.max(parent.radius * 2, control.visualPosition * parent.width); height: parent.height; radius: 3
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(theme.accent, 1.18) }
                GradientStop { position: 1; color: Qt.darker(theme.accent, 1.25) }
            }
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: 20; height: 20; radius: 10
        color: "#FFFFFF"
        border.color: theme.accent; border.width: 2
        scale: control.pressed || control.hovered ? 1.1 : 1.0
        Behavior on scale { NumberAnimation { duration: 100 } }
        Rectangle { z: -1; anchors.centerIn: parent; width: 30; height: 30; radius: 15; color: theme.tint(0.22) }
    }
}
