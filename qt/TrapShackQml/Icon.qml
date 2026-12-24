import QtQuick
import QtQuick.Shapes
import TrapShack 1.0

Item {
    id: icon
    property string path: ""
    property color color: "white"
    property real size: 20
    property real stroke: 1.8
    property color fill: "transparent"
    implicitWidth: size; implicitHeight: size       /* a layout follows these when the window changes size */

    Shape {
        width: 24; height: 24
        ShapeClip { }
        scale: icon.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: icon.color
            strokeWidth: icon.stroke
            fillColor: icon.fill
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.path }
        }
    }
}
