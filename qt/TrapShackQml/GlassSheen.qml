import QtQuick

/* A hairline of light along the top edge of any rounded panel. Draws
   nothing per frame, so it costs nothing while the app sits still */
Rectangle {
    readonly property real round: parent.radius
    x: round * 0.6; y: 0
    width: parent.width - round * 1.2; height: 1
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
        GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.10) }
        GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
    }
}
