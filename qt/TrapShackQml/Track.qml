import QtQuick

/* How far along something is: a groove, lit up to there. part: 0 to 1 */
Rectangle {
    id: track
    property real part: 0
    height: px(7); radius: height / 2
    color: "#333336"
    Rectangle {
        width: Math.max(parent.height, Math.min(1, track.part) * parent.width); height: parent.height; radius: parent.radius
        visible: track.part >= 0
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.lighter(theme.bright, 1.25) }
            GradientStop { position: 0.45; color: theme.bright }
            GradientStop { position: 1.0; color: Qt.darker(theme.bright, 1.35) }
        }
    }
}
