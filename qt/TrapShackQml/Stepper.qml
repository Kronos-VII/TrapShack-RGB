import QtQuick
import TrapShack 1.0

/* A whole number with a step up and down beside it; the mouse wheel and the
   arrow keys turn it too */
Item {
    id: stepper
    property int value
    property int from: 0
    property int to: 100
    property int step: 1
    property string unit
    property string name
    signal picked(int value)
    function turn(by) { var v = Math.max(from, Math.min(to, value + by * step)); if(v !== value) picked(v) }
    implicitWidth: px(118); implicitHeight: px(32)
    activeFocusOnTab: enabled
    Keys.onUpPressed: turn(1)
    Keys.onDownPressed: turn(-1)
    Accessible.role: Accessible.SpinBox
    Accessible.name: name + ": " + value + unit
    Surface { look: SurfaceArt.Field }
    Text { width: parent.width - px(28); anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignHCenter; text: stepper.value + stepper.unit; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.features: { "tnum": 1 } }
    Rectangle { x: parent.width - px(29); width: 1; height: parent.height; color: theme.line }
    WheelHandler { onWheel: (w) => stepper.turn(w.angleDelta.y > 0 ? 1 : -1) }
    Repeater {
        model: [ { icon: icons.up, by: 1 }, { icon: icons.chevron, by: -1 } ]
        Item {
            x: stepper.width - px(28); y: index * stepper.height / 2; width: px(28); height: stepper.height / 2
            Icon { anchors.centerIn: parent; path: modelData.icon; size: px(15); stroke: 2.4; color: area.containsMouse ? "#FFFFFF" : theme.soft }
            MouseArea {
                id: area
                anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                onPressed: { stepper.forceActiveFocus(); stepper.turn(modelData.by); again.interval = 400; again.start() }
                onReleased: again.stop()
                onCanceled: again.stop()
                Timer { id: again; repeat: true; onTriggered: { interval = 60; stepper.turn(modelData.by) } }
            }
        }
    }
    FocusRing { round: theme.r }
}
