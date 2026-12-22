import QtQuick

/* The two slanted strokes before a title */
Row {
    id: mark
    property real size: px(20)
    width: size * 1.24; height: size
    spacing: size * 0.20
    Repeater {
        model: 2
        Rectangle {
            width: mark.size * 0.27; height: mark.size
            color: theme.bright; antialiasing: true
            transform: Matrix4x4 { matrix: Qt.matrix4x4(1, -0.50, 0, mark.size * 0.50, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1) }
        }
    }
}
