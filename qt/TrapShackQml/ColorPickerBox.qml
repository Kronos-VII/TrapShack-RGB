import QtQuick
import QtQuick.Layouts

/* Saturation/brightness square with a hue bar under it.
   Set `value` from outside; `picked(color)` fires while dragging */
ColumnLayout {
    id: box
    property color value: "#FF0000"
    property bool dragging: false
    property real h: 0
    property real s: 1
    property real v: 1
    signal picked(color c)
    spacing: 14

    function sync() {
        if(dragging) return
        if(value.hsvHue >= 0) h = value.hsvHue
        s = value.hsvSaturation
        v = value.hsvValue
    }
    onValueChanged: sync()
    Component.onCompleted: sync()
    function emitPick() { picked(app.hsv(h, s, v)) }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 120
        Rectangle {
            id: area
            anchors.fill: parent
            radius: 16
            color: app.hsv(box.h, 1, 1)
            Rectangle {
                anchors.fill: parent; radius: 16
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#FFFFFFFF" }
                    GradientStop { position: 1; color: "#00FFFFFF" }
                }
            }
            Rectangle {
                anchors.fill: parent; radius: 16
                gradient: Gradient {
                    GradientStop { position: 0; color: "#00000000" }
                    GradientStop { position: 1; color: "#FF000000" }
                }
            }
            Rectangle { anchors.fill: parent; radius: 16; color: "transparent"; border.color: theme.line }
        }
        Rectangle {
            width: 22; height: 22; radius: 11
            x: box.s * area.width - width / 2
            y: (1 - box.v) * area.height - height / 2
            color: app.hsv(box.h, box.s, box.v)
            border.color: "#FFFFFF"; border.width: 3
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.CrossCursor
            function at(mx, my) {
                box.s = Math.max(0, Math.min(1, mx / width))
                box.v = Math.max(0, Math.min(1, 1 - my / height))
                box.emitPick()
            }
            onPressed: (m) => { box.dragging = true; at(m.x, m.y) }
            onPositionChanged: (m) => { if(pressed) at(m.x, m.y) }
            onReleased: box.dragging = false
        }
    }

    Item {
        Layout.fillWidth: true
        implicitHeight: 20
        Rectangle {
            anchors.fill: parent; anchors.topMargin: 4; anchors.bottomMargin: 4
            radius: 6
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.000; color: "#FF0000" }
                GradientStop { position: 0.167; color: "#FFFF00" }
                GradientStop { position: 0.333; color: "#00FF00" }
                GradientStop { position: 0.500; color: "#00FFFF" }
                GradientStop { position: 0.667; color: "#0000FF" }
                GradientStop { position: 0.833; color: "#FF00FF" }
                GradientStop { position: 1.000; color: "#FF0000" }
            }
        }
        Rectangle {
            width: 20; height: 20; radius: 10
            x: box.h * parent.width - width / 2
            color: app.hsv(box.h, 1, 1)
            border.color: "#FFFFFF"; border.width: 3
        }
        MouseArea {
            anchors.fill: parent; anchors.margins: -6
            cursorShape: Qt.PointingHandCursor
            function at(mx) {
                box.h = Math.max(0, Math.min(0.999, (mx - 6) / (width - 12)))
                if(box.s < 0.05) box.s = 1
                if(box.v < 0.05) box.v = 1
                box.emitPick()
            }
            onPressed: (m) => { box.dragging = true; at(m.x) }
            onPositionChanged: (m) => { if(pressed) at(m.x) }
            onReleased: box.dragging = false
        }
    }
}
