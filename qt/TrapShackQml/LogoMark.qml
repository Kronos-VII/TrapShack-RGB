import QtQuick
import TrapShack 1.0

/* The TrapShack RGB mark: a light bulb whose glass is an RGB fan ring.
   The ring is your lighting: its colour, and moving effects like Rainbow,
   Aurora or Galaxy flowing round it. Pulsing effects (Breathing, Flash,
   Heartbeat, Starlight) show their colour steadily instead of pulsing,
   and the ring goes grey when the lights are off */
Item {
    id: mark
    property bool tile: true
    readonly property real k: width / 512
    readonly property bool pulsing: [1, 2, 6, 8].indexOf(app.effect) >= 0
    readonly property bool flowing: app.isOn && !pulsing && app.effect !== 0
    implicitWidth: 32; implicitHeight: 32

    Rectangle {
        visible: mark.tile
        anchors.fill: parent
        radius: width * 0.22
        color: "#0A0A0D"
        border.color: Qt.rgba(1, 1, 1, 0.07)
    }

    EffectSwatch {
        x: (256 - 367.5 / 2) * mark.k
        y: (202 - 367.5 / 2) * mark.k
        width: 367.5 * mark.k; height: width
        ring: true; orb: false
        gap: 60; inner: 0.796; inset: 0.10
        glow: mark.width >= 48 && app.isOn
        effect: mark.flowing ? app.effect : 0
        color: app.isOn ? app.color : "#55555F"
        brightness: 100
        speed: app.speed
        animate: mark.flowing && (Qt.application.state === Qt.ApplicationActive || app.demo)
    }

    Image {
        anchors.fill: parent
        source: "qrc:/images/logo_mark.png"
        sourceSize.width: Math.max(64, mark.width * 2)
        sourceSize.height: Math.max(64, mark.width * 2)
        smooth: true; mipmap: true
    }
}
