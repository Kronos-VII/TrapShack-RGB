import QtQuick

/* The two slanted strokes before a title */
Row {
    id: mark
    property real size: 12
    width: size * 0.95; height: size
    spacing: size * 0.18
    Repeater {
        model: 2
        Rectangle {
            width: mark.size * 0.21; height: mark.size
            color: theme.accent; antialiasing: true
            transform: Matrix4x4 { matrix: Qt.matrix4x4(1, -0.38, 0, mark.size * 0.38, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1) }
        }
    }
}
