import QtQuick
import QtQuick.Shapes
import TrapShack 1.0

/* Your PC, drawn as a tempered-glass case seen from the front corner and
   lit by your lighting. Through the glass: the motherboard, RAM, graphics
   card and AIO pump; on the front, three intake fans; on top, two exhaust
   fans. The fan rings play the effect, the frame's edges glow with it and
   the light spills onto the floor. Blades turn at your real fan speed.
   Square: width = height */
Item {
    id: pc
    property int   effect: app.effect
    property color tint: app.color
    property int   brightness: app.isOn ? Math.max(25, app.brightness) : 0
    property int   speed: app.speed
    property real  fanRpm: 0
    readonly property bool live: Qt.application.state === Qt.ApplicationActive || app.demo
    readonly property real s: Math.min(width, height)
    readonly property bool lit: brightness > 0

    /*---------------------------------------------------*\
    | The light colour for the case itself: your colour, |
    | or for Rainbow, Aurora and the other scenes, a     |
    | slow drift through the scene's own colours         |
    \*---------------------------------------------------*/
    readonly property bool flowing: pc.effect === app.effect && theme.palette.length >= 2
    property real drift: 0
    Timer {
        interval: 60; repeat: true
        running: pc.flowing && pc.lit && pc.live && pc.visible
        onTriggered: pc.drift = (pc.drift + interval / 14000) % 1
    }
    function lightAt(o) {
        if(!pc.lit) return Qt.rgba(0.30, 0.30, 0.36, 1)
        if(pc.flowing) return theme.flow((pc.drift + o) % 1)
        if(pc.effect !== app.effect && app.effects.length > 0) {
            /* Hover preview of a scene: a neutral light rather than your colour */
            for(var i = 0; i < app.effects.length; i++)
                if(app.effects[i].id === pc.effect && app.effects[i].scene) return Qt.rgba(0.72, 0.72, 0.82, 1)
        }
        return pc.effect === app.effect && !app.usesColor ? app.glow : pc.tint
    }
    readonly property color lightA: lightAt(0)
    readonly property color lightB: lightAt(0.33)
    readonly property color lightC: lightAt(0.66)
    function a(c, al) { return Qt.rgba(c.r, c.g, c.b, al) }

    /*---------------------------------------------------*\
    | Geometry, as fractions of the square:              |
    | the glass side is the big face; the front and top  |
    | go back along the depth vector                     |
    \*---------------------------------------------------*/
    readonly property real sx: 0.07 * s      /* glass face left   */
    readonly property real sy: 0.30 * s      /* glass face top    */
    readonly property real sw: 0.60 * s      /* glass face width  */
    readonly property real sh: 0.60 * s      /* glass face height */
    readonly property real dx: 0.25 * s      /* depth vector      */
    readonly property real dy: -0.17 * s
    readonly property real dl: Math.sqrt(dx * dx + dy * dy)

    /* Light on the floor */
    Shape {
        visible: !app.softwareRendering
        anchors.fill: parent
        opacity: pc.lit ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 300 } }
        preferredRendererType: Shape.GeometryRenderer
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: pc.sx + pc.sw * 0.62; centerY: pc.sy + pc.sh + pc.s * 0.01
                centerRadius: pc.s * 0.46
                focalX: centerX; focalY: centerY
                GradientStop { position: 0.0; color: pc.a(pc.lightA, 0.30) }
                GradientStop { position: 0.45; color: pc.a(pc.lightB, 0.10) }
                GradientStop { position: 1.0; color: pc.a(pc.lightB, 0.0) }
            }
            PathAngleArc { centerX: pc.sx + pc.sw * 0.62; centerY: pc.sy + pc.sh + pc.s * 0.01; radiusX: pc.s * 0.48; radiusY: pc.s * 0.09; startAngle: 0; sweepAngle: 360 }
        }
    }

    /*---------------------------------------------------*\
    | Top: two exhaust fans                              |
    \*---------------------------------------------------*/
    Item {
        id: topFace
        width: pc.sw; height: pc.dl
        /* local x runs along the glass edge, local y from the back edge to the front */
        transform: Matrix4x4 {
            matrix: Qt.matrix4x4(1, -pc.dx / pc.dl, 0, pc.sx + pc.dx,
                                 0, -pc.dy / pc.dl, 0, pc.sy + pc.dy,
                                 0, 0, 1, 0,
                                 0, 0, 0, 1)
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#121218" }
                GradientStop { position: 1.0; color: "#1C1C24" }
            }
        }
        Repeater {
            model: 2
            RgbFan {
                size: topFace.height * 0.62
                x: topFace.width * (0.30 + index * 0.36) - size / 2
                y: (topFace.height - size) / 2
            }
        }
    }

    /*---------------------------------------------------*\
    | Front: three intake fans                           |
    \*---------------------------------------------------*/
    Item {
        id: front
        width: pc.dl; height: pc.sh
        transform: Matrix4x4 {
            matrix: Qt.matrix4x4(pc.dx / pc.dl, 0, 0, pc.sx + pc.sw,
                                 pc.dy / pc.dl, 1, 0, pc.sy,
                                 0, 0, 1, 0,
                                 0, 0, 0, 1)
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#17171E" }
                GradientStop { position: 1.0; color: "#0E0E13" }
            }
        }
        Repeater {
            model: 3
            RgbFan {
                size: Math.min(front.width * 0.80, front.height * 0.29)
                x: (front.width - size) / 2
                y: front.height * (0.05 + index * 0.31) + (front.height * 0.29 - size) / 2
            }
        }
    }

    /*---------------------------------------------------*\
    | Glass side: the inside of the PC                   |
    \*---------------------------------------------------*/
    Item {
        id: glass
        x: pc.sx; y: pc.sy; width: pc.sw; height: pc.sh
        clip: true

        /* Back wall, lit from the fans */
        Rectangle {
            anchors.fill: parent
            color: "#0A0A0E"
        }
        Rectangle {
            anchors.fill: parent
            opacity: pc.lit ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 300 } }
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: pc.a(pc.lightC, 0.05) }
                GradientStop { position: 0.6; color: pc.a(pc.lightB, 0.08) }
                GradientStop { position: 1.0; color: pc.a(pc.lightA, 0.20) }
            }
        }

        /* Motherboard */
        Rectangle {
            x: glass.width * 0.08; y: glass.height * 0.06
            width: glass.width * 0.62; height: glass.height * 0.66
            radius: pc.s * 0.006
            color: "#111117"
            border.color: Qt.rgba(1, 1, 1, 0.06)
            Rectangle { x: parent.width * 0.60; y: parent.height * 0.74; width: parent.width * 0.30; height: parent.height * 0.13; radius: 2; color: "#17171E"; border.color: Qt.rgba(1, 1, 1, 0.06) }
            Repeater {
                model: 3
                Rectangle { x: parent.width * 0.08; y: parent.height * (0.70 + index * 0.05); width: parent.width * (0.42 - index * 0.08); height: 1; color: Qt.rgba(1, 1, 1, 0.05) }
            }
        }

        /* RAM: four sticks with lit tops */
        Repeater {
            model: 4
            Rectangle {
                x: glass.width * (0.49 + index * 0.045); y: glass.height * 0.10
                width: glass.width * 0.026; height: glass.height * 0.27
                radius: 1.5
                color: "#1A1A22"
                EffectPreview {
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    height: parent.height * 0.24
                    radius: 1.5
                    effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                    animate: pc.live
                }
            }
        }

        /* AIO pump on the CPU, with its tubes */
        Rectangle {
            x: glass.width * 0.24; y: glass.height * 0.34
            width: pc.s * 0.012; height: glass.height * 0.10; radius: width / 2
            color: "#202028"
        }
        Rectangle {
            x: glass.width * 0.33; y: glass.height * 0.34
            width: pc.s * 0.012; height: glass.height * 0.10; radius: width / 2
            color: "#202028"
        }
        RgbFan {
            x: glass.width * 0.17; y: glass.height * 0.12
            size: glass.width * 0.24
            pump: true
        }

        /* Graphics card with its light bar */
        Rectangle {
            x: glass.width * 0.06; y: glass.height * 0.53
            width: glass.width * 0.70; height: glass.height * 0.12
            radius: pc.s * 0.008
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#22222B" }
                GradientStop { position: 1.0; color: "#16161D" }
            }
            border.color: Qt.rgba(1, 1, 1, 0.07)
            Repeater {
                model: 10
                Rectangle { x: parent.width * (0.16 + index * 0.07); y: parent.height * 0.18; width: 1; height: parent.height * 0.36; color: Qt.rgba(1, 1, 1, 0.06) }
            }
            EffectPreview {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.leftMargin: parent.width * 0.05; anchors.rightMargin: parent.width * 0.05; anchors.bottomMargin: parent.height * 0.16
                height: Math.max(2, parent.height * 0.12)
                radius: height / 2
                effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                animate: pc.live
            }
        }

        /* PSU shroud with a light strip and the name */
        Rectangle {
            x: 0; y: glass.height * 0.80
            width: glass.width; height: glass.height - y
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#15151B" }
                GradientStop { position: 1.0; color: "#0E0E12" }
            }
            EffectPreview {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                height: Math.max(2, pc.s * 0.007)
                effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
                animate: pc.live
            }
            Text {
                anchors.left: parent.left; anchors.leftMargin: glass.width * 0.07
                anchors.verticalCenter: parent.verticalCenter
                text: "TRAPSHACK"
                color: Qt.rgba(1, 1, 1, 0.16)
                font.family: theme.display; font.pixelSize: Math.max(7, Math.round(pc.s * 0.032)); font.weight: Font.Bold; font.letterSpacing: 2
            }
        }

        /* The glass: a tint, a reflection streak and a sheen */
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0;  color: Qt.rgba(1, 1, 1, 0.06) }
                GradientStop { position: 0.30; color: Qt.rgba(1, 1, 1, 0.0) }
                GradientStop { position: 0.80; color: Qt.rgba(1, 1, 1, 0.0) }
                GradientStop { position: 1.0;  color: Qt.rgba(1, 1, 1, 0.03) }
            }
        }
        Rectangle {
            x: glass.width * 0.10; y: -glass.height * 0.4
            width: glass.width * 0.14; height: glass.height * 1.8
            rotation: 24
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.05) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
            }
        }
        Rectangle {
            x: glass.width * 0.27; y: -glass.height * 0.4
            width: glass.width * 0.05; height: glass.height * 1.8
            rotation: 24
            color: Qt.rgba(1, 1, 1, 0.025)
        }
    }

    /*---------------------------------------------------*\
    | The frame: dark aluminium edges with a line of     |
    | light running along them, like the glow off the    |
    | fans catching the case                             |
    \*---------------------------------------------------*/
    Shape {
        id: frame
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        readonly property real x0: pc.sx
        readonly property real y0: pc.sy
        readonly property real x1: pc.sx + pc.sw
        readonly property real y1: pc.sy + pc.sh
        readonly property var edges: [
            /* glass face */
            Qt.point(x0, y0), Qt.point(x1, y0), Qt.point(x1, y1), Qt.point(x0, y1), Qt.point(x0, y0),
            /* top: back edge */
            Qt.point(x0 + pc.dx, y0 + pc.dy), Qt.point(x1 + pc.dx, y0 + pc.dy), Qt.point(x1, y0),
            /* front: far edge down to the floor */
            Qt.point(x1 + pc.dx, y0 + pc.dy), Qt.point(x1 + pc.dx, y1 + pc.dy), Qt.point(x1, y1)
        ]

        /* Soft glow */
        ShapePath {
            fillColor: "transparent"
            strokeColor: pc.lit ? pc.a(pc.lightB, 0.22) : "transparent"
            strokeWidth: Math.max(3, pc.s * 0.022)
            joinStyle: ShapePath.RoundJoin; capStyle: ShapePath.RoundCap
            PathPolyline { path: frame.edges }
        }
        /* Metal */
        ShapePath {
            fillColor: "transparent"
            strokeColor: "#25252E"
            strokeWidth: Math.max(2, pc.s * 0.010)
            joinStyle: ShapePath.RoundJoin; capStyle: ShapePath.RoundCap
            PathPolyline { path: frame.edges }
        }
        /* Light line */
        ShapePath {
            fillColor: "transparent"
            strokeWidth: Math.max(1, pc.s * 0.0035)
            joinStyle: ShapePath.RoundJoin; capStyle: ShapePath.RoundCap
            strokeColor: pc.lit ? pc.a(Qt.lighter(pc.lightA, 1.15), 0.95) : Qt.rgba(1, 1, 1, 0.12)
            PathPolyline { path: frame.edges }
        }
    }

    /* Feet */
    Repeater {
        model: [ Qt.point(pc.sx + pc.sw * 0.08, pc.sy + pc.sh), Qt.point(pc.sx + pc.sw * 0.84, pc.sy + pc.sh), Qt.point(pc.sx + pc.sw + pc.dx * 0.86, pc.sy + pc.sh + pc.dy * 0.86) ]
        Rectangle {
            x: modelData.x; y: modelData.y + pc.s * 0.004
            width: pc.s * 0.07; height: pc.s * 0.016; radius: height / 2
            color: "#0B0B0F"
            border.color: Qt.rgba(1, 1, 1, 0.06)
        }
    }

    /* One RGB fan: an effect-lit ring around turning blades */
    component RgbFan: Item {
        id: fan
        property real size: 40
        property bool pump: false
        width: size; height: size

        /* The light ring, with its glow spilling past the frame */
        EffectSwatch {
            anchors.centerIn: parent
            width: fan.size * 1.24; height: width
            ring: true
            orb: false
            glow: pc.lit
            effect: pc.effect; color: pc.tint; brightness: pc.brightness; speed: pc.speed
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
            color: Qt.rgba(0.85, 0.85, 0.9, 0.38)
        }
        /* Pump: a cap with the logo instead of blades */
        Rectangle {
            visible: fan.pump
            anchors.centerIn: parent
            width: fan.size * 0.5; height: width; radius: width / 2
            color: "#15151B"
            border.color: Qt.rgba(1, 1, 1, 0.10)
            Text { anchors.centerIn: parent; text: "TS"; color: Qt.rgba(1, 1, 1, 0.38); font.family: theme.display; font.pixelSize: Math.max(6, Math.round(fan.size * 0.16)); font.weight: Font.Bold }
        }
        Rectangle { visible: !fan.pump; anchors.centerIn: parent; width: fan.size * 0.16; height: width; radius: width / 2; color: "#16161C"; border.color: Qt.rgba(1, 1, 1, 0.12) }
    }
}
