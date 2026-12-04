import QtQuick
import QtQuick.Shapes

/* A fan whose blades turn at a speed that follows its RPM */
Item {
    id: fan
    property real rpm: 0
    property bool running: rpm > 50
    property color color: theme.accent
    property real size: 64
    width: size; height: size

    /* Milliseconds per turn: 2000 rpm reads as one turn every 0.6 s */
    readonly property int period: rpm > 50 ? Math.max(260, Math.min(4000, 1200000 / rpm)) : 0

    Rectangle {
        anchors.fill: parent; radius: width / 2
        color: Qt.rgba(1, 1, 1, 0.03)
        border.color: Qt.rgba(fan.color.r, fan.color.g, fan.color.b, 0.35); border.width: 1.5
    }

    Item {
        id: rotor
        anchors.fill: parent
        Repeater {
            model: 7
            Shape {
                anchors.fill: parent
                rotation: index * 360 / 7
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    fillColor: Qt.rgba(fan.color.r, fan.color.g, fan.color.b, 0.78)
                    strokeColor: "transparent"
                    /* A swept blade from the hub out to the rim */
                    startX: fan.size * 0.45; startY: fan.size * 0.40
                    PathQuad { x: fan.size * 0.40; y: fan.size * 0.07; controlX: fan.size * 0.30; controlY: fan.size * 0.22 }
                    PathQuad { x: fan.size * 0.68; y: fan.size * 0.11; controlX: fan.size * 0.56; controlY: fan.size * 0.03 }
                    PathQuad { x: fan.size * 0.56; y: fan.size * 0.40; controlX: fan.size * 0.58; controlY: fan.size * 0.24 }
                }
            }
        }
        /* Turns by elapsed time, so a new RPM reading changes the speed
           smoothly instead of restarting the spin */
        FrameAnimation {
            running: fan.running && fan.visible
            onTriggered: rotor.rotation = (rotor.rotation + frameTime * 360000 / Math.max(260, fan.period)) % 360
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: fan.size * 0.26; height: width; radius: width / 2
        color: "#0B0B10"
        border.color: Qt.rgba(fan.color.r, fan.color.g, fan.color.b, 0.6); border.width: 1.5
    }
}
