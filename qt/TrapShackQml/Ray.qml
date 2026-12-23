import QtQuick

/* A thin line of light, white in its middle */
Item {
    id: ray
    height: px(14)
    Rectangle {
        anchors.centerIn: parent; width: parent.width; height: Math.max(1, px(2))
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: theme.tint(0) }
            GradientStop { position: 0.3; color: theme.tint(0.85) }
            GradientStop { position: 0.5; color: Qt.tint(theme.bright, "#C0FFFFFF") }
            GradientStop { position: 0.7; color: theme.tint(0.85) }
            GradientStop { position: 1.0; color: theme.tint(0) }
        }
    }
    Repeater {
        model: 3
        Rectangle {
            anchors.centerIn: parent; width: ray.width * (0.62 - index * 0.16); height: Math.round(ray.height * (1 - index * 0.28)); radius: height / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: theme.tint(0) }
                GradientStop { position: 0.5; color: theme.tint(0.20) }
                GradientStop { position: 1.0; color: theme.tint(0) }
            }
        }
    }
}
