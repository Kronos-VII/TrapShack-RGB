import QtQuick

/* Glass, done cheaply: a hairline of light along the top edge and a soft
   reflection over the upper half. Put inside any rounded panel. Draws
   nothing per frame, so it costs nothing while the app sits still */
Item {
    id: sheen
    anchors.fill: parent
    property real radius: parent.radius
    property real strength: 1.0
    z: 0

    /* Reflection on the upper half */
    Rectangle {
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.margins: 1
        height: parent.height * 0.5
        radius: Math.max(0, sheen.radius - 1)
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.045 * sheen.strength) }
            GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
        }
    }
    /* Hairline where light catches the edge */
    Rectangle {
        x: sheen.radius * 0.6; width: parent.width - sheen.radius * 1.2; height: 1; y: 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
            GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.16 * sheen.strength) }
            GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
        }
    }
}
