import QtQuick
import QtQuick.Shapes
import TrapShack 1.0

/* A rounded progress ring: value 0..1 over a 270 degree arc */
Item {
    id: ring
    property real value: 0
    property color color: theme.accent
    property real thickness: 7
    property string label: ""
    property int labelSize: 17
    implicitWidth: 76; implicitHeight: 76

    Behavior on value { NumberAnimation { duration: 600; easing.type: Easing.OutCubic } }

    Shape {
        anchors.fill: parent
        ShapeClip { }
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Qt.rgba(1, 1, 1, 0.06); strokeWidth: ring.thickness; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.width / 2 - ring.thickness; radiusY: radiusX; startAngle: 135; sweepAngle: 270 }
        }
        ShapePath {
            strokeColor: ring.color; strokeWidth: ring.thickness; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.width / 2 - ring.thickness; radiusY: radiusX; startAngle: 135; sweepAngle: Math.max(0.5, 270 * Math.min(1, Math.max(0, ring.value))) }
        }
    }
    Text { anchors.centerIn: parent; text: ring.label; color: theme.text; font.family: theme.display; font.pixelSize: ring.labelSize; font.weight: Font.Bold }
}
