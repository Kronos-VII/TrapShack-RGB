import QtQuick

/* A placeholder that glows gently while something loads.
   A soft band of light sweeps across it; still when the CPU draws */
Rectangle {
    id: sh
    color: Qt.rgba(1, 1, 1, 0.045)
    clip: true
    Rectangle {
        id: band
        width: sh.width * 0.6; height: sh.height
        visible: !app.softwareRendering
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.06) }
            GradientStop { position: 1.0; color: "transparent" }
        }
        NumberAnimation on x { from: -band.width; to: sh.width; duration: 1400; loops: Animation.Infinite; running: sh.visible && !app.softwareRendering && !app.reducedMotion && root.inFront; easing.type: Easing.InOutSine }
    }
}
