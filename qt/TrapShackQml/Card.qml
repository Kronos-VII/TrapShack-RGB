import QtQuick

/* Glass card with a faint top sheen */
Rectangle {
    radius: 20
    color: theme.card
    border.color: theme.line
    border.width: 1

    Rectangle {
        x: parent.radius; width: parent.width - parent.radius * 2; height: 1; y: 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0) }
            GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.09) }
            GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
        }
    }
}
