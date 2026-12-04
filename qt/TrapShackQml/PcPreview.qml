import QtQuick
import TrapShack 1.0

/* A PC seen through its glass side panel, lit by your lighting: three
   front fans, a rear fan and an AIO pump glow with the effect that's
   playing, and the RAM, graphics card and PSU shroud carry light strips.
   The fan blades turn at your real fan speed. Height is 1.2 x width */
Item {
    id: pc
    property int   effect: app.effect
    property color tint: app.color
    property int   brightness: app.isOn ? Math.max(25, app.brightness) : 0
    property int   speed: app.speed
    property real  fanRpm: 0
    readonly property bool live: Qt.application.state === Qt.ApplicationActive
    readonly property real w: width
    readonly property real h: height

    /* What the parts show: the effect while the lights are on, dark when off */
    readonly property bool lit: brightness > 0

    /* Soft light spilling onto the desk under the case */
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.bottom; anchors.topMargin: -pc.h * 0.02
        width: pc.w * 1.1; height: pc.h * 0.08; radius: height / 2
        opacity: pc.lit ? 0.5 : 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: Qt.rgba(pc.tint.r, pc.tint.g, pc.tint.b, 0.35) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    /* The case */
    Rectangle {
        id: shell
        anchors.fill: parent
        radius: pc.w * 0.06
        border.color: Qt.rgba(1, 1, 1, 0.12)
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#17171D" }
            GradientStop { position: 1.0; color: "#0C0C10" }
        }

        /* Glass side panel */
        Rectangle {
            id: glass
            x: pc.w * 0.045; y: pc.h * 0.035
            width: pc.w * 0.91; height: pc.h * 0.93
            radius: pc.w * 0.04
            color: "#08080C"
            border.color: Qt.rgba(1, 1, 1, 0.07)
            clip: true

            /* Inside light: a wash of the colour from the fans */
            Rectangle {
                anchors.fill: parent
                opacity: pc.lit ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 250 } }
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Qt.rgba(pc.tint.r, pc.tint.g, pc.tint.b, 0.05) }
                    GradientStop { position: 1.0; color: Qt.rgba(pc.tint.r, pc.tint.g, pc.tint.b, 0.12) }
                }
            }

            /* Motherboard */
            Rectangle {
                x: pc.w * 0.05; y: pc.h * 0.05
                width: pc.w * 0.56; height: pc.h * 0.58
                radius: pc.w * 0.015
                color: "#111117"
                border.color: Qt.rgba(1, 1, 1, 0.05)
                /* A few traces and the chipset cover */
                Rectangle { x: parent.width * 0.62; y: parent.height * 0.70; width: parent.width * 0.26; height: parent.height * 0.14; radius: 3; color: "#16161D"; border.color: Qt.rgba(1, 1, 1, 0.05) }
                Rectangle { x: parent.width * 0.08; y: parent.height * 0.62; width: parent.width * 0.4; height: 1; color: Qt.rgba(1, 1, 1, 0.05) }
                Rectangle { x: parent.width * 0.08; y: parent.height * 0.66; width: parent.width * 0.3; height: 1; color: Qt.rgba(1, 1, 1, 0.05) }
            }

            /* RAM: four sticks with lit tops */
            Repeater {
                model: 4
                Rectangle {
                    x: pc.w * (0.445 + index * 0.032); y: pc.h * 0.09
                    width: pc.w * 0.02; height: pc.h * 0.22
                    radius: 2
                    color: "#1A1A22"
                    EffectPreview {
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                        height: parent.height * 0.22
                        radius: 2
                        effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                        animate: pc.live
                    }
                }
            }

            /* Graphics card with its light bar */
            Rectangle {
                x: pc.w * 0.07; y: pc.h * 0.47
                width: pc.w * 0.56; height: pc.h * 0.085
                radius: pc.w * 0.012
                color: "#1A1A21"
                border.color: Qt.rgba(1, 1, 1, 0.06)
                EffectPreview {
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                    anchors.leftMargin: parent.width * 0.06; anchors.rightMargin: parent.width * 0.06; anchors.bottomMargin: parent.height * 0.18
                    height: Math.max(2, parent.height * 0.12)
                    radius: height / 2
                    effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                    animate: pc.live
                }
            }

            /* PSU shroud with a light strip and the name */
            Rectangle {
                x: 0; y: pc.h * 0.72
                width: parent.width; height: parent.height - y
                color: "#111116"
                border.color: Qt.rgba(1, 1, 1, 0.05)
                EffectPreview {
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    height: Math.max(2, pc.h * 0.008)
                    effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                    animate: pc.live
                }
                Text {
                    anchors.left: parent.left; anchors.leftMargin: pc.w * 0.07
                    anchors.verticalCenter: parent.verticalCenter
                    text: "TRAPSHACK"
                    color: Qt.rgba(1, 1, 1, 0.16)
                    font.family: theme.display; font.pixelSize: Math.max(8, Math.round(pc.w * 0.045)); font.weight: Font.Bold; font.letterSpacing: 2
                }
            }

            /* AIO pump on the CPU */
            RgbFan {
                x: pc.w * 0.20; y: pc.h * 0.12
                size: pc.w * 0.17
                pump: true
            }

            /* Rear exhaust */
            RgbFan {
                x: pc.w * 0.005; y: pc.h * 0.035
                size: pc.w * 0.17
            }

            /* Three front intakes */
            Repeater {
                model: 3
                RgbFan {
                    x: pc.w * 0.665
                    y: pc.h * 0.05 + index * pc.w * 0.235
                    size: pc.w * 0.215
                }
            }

            /* Glass reflection */
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0;  color: Qt.rgba(1, 1, 1, 0.05) }
                    GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.0) }
                    GradientStop { position: 0.75; color: Qt.rgba(1, 1, 1, 0.0) }
                    GradientStop { position: 1.0;  color: Qt.rgba(1, 1, 1, 0.025) }
                }
            }
        }

        GlassSheen { strength: 0.7 }
    }

    /* One RGB fan: an effect-lit ring around turning blades */
    component RgbFan: Item {
        id: fan
        property real size: 40
        property bool pump: false
        width: size; height: size

        EffectFrame {
            anchors.fill: parent
            radius: width / 2
            effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
            glow: pc.lit
            animate: pc.live
        }
        /* The dark middle the blades sit in */
        Rectangle {
            anchors.centerIn: parent
            width: fan.size * 0.74; height: width; radius: width / 2
            color: "#0A0A0E"
            border.color: Qt.rgba(1, 1, 1, 0.08)
        }
        FanRotor {
            visible: !fan.pump
            anchors.centerIn: parent
            width: fan.size * 0.66; height: width
            rpm: pc.fanRpm
            color: Qt.rgba(0.85, 0.85, 0.9, 0.35)
        }
        /* Pump: a cap with the light behind it instead of blades */
        Rectangle {
            visible: fan.pump
            anchors.centerIn: parent
            width: fan.size * 0.5; height: width; radius: width / 2
            color: "#15151B"
            border.color: Qt.rgba(1, 1, 1, 0.10)
            Text { anchors.centerIn: parent; text: "TS"; color: Qt.rgba(1, 1, 1, 0.35); font.family: theme.display; font.pixelSize: Math.max(7, Math.round(fan.size * 0.16)); font.weight: Font.Bold }
        }
        Rectangle { visible: !fan.pump; anchors.centerIn: parent; width: fan.size * 0.16; height: width; radius: width / 2; color: "#16161C"; border.color: Qt.rgba(1, 1, 1, 0.12) }
    }
}
