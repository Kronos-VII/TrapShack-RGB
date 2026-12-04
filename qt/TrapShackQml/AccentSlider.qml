import QtQuick
import QtQuick.Controls.Basic

/* Accent slider; reports while dragging through moved() */
Slider {
    id: control
    from: 0; to: 100; stepSize: 1
    implicitHeight: 26
    signal moved2(int value)
    onMoved: moved2(Math.round(value))

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth; height: 6; radius: 3
        color: Qt.rgba(1, 1, 1, 0.10)
        Rectangle {
            width: control.visualPosition * parent.width; height: parent.height; radius: 3
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: theme.tint(0.55) }
                GradientStop { position: 1; color: theme.accent }
            }
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: 18; height: 18; radius: 9
        color: "#FFFFFF"
        border.color: theme.accent; border.width: 3
        scale: control.pressed ? 1.15 : 1.0
        Behavior on scale { NumberAnimation { duration: 90 } }
    }
}
