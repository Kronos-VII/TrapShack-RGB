import QtQuick
import QtQuick.Layouts

/* One zone's LEDs in their real shape: a strip, a ring, a grid
   (keyboards and panels) or a single light. `leds` is every LED's
   colour on the device; the zone picks its own from `start` */
Item {
    id: zone
    property var info
    property var leds: []
    readonly property string shape: info ? info.shape : "linear"
    readonly property int count: info ? info.count : 0
    readonly property int start: info ? info.start : 0
    function led(i) { var c = leds[start + i]; return (!c || c === "#000000") ? "#1C1C24" : c }

    implicitHeight: shape === "ring" ? 170 : shape === "matrix" ? grid.implicitHeight : shape === "single" ? 64 : strip.implicitHeight

    /* Strip */
    Flow {
        id: strip
        visible: zone.shape === "linear"
        width: parent.width
        spacing: 6
        Repeater {
            model: zone.shape === "linear" ? zone.count : 0
            Rectangle {
                width: 14; height: 14; radius: 7
                color: zone.led(index)
                border.color: Qt.rgba(1, 1, 1, 0.10)
                Rectangle { anchors.centerIn: parent; width: 22; height: 22; radius: 11; z: -1; color: zone.led(index); opacity: 0.18 }
            }
        }
    }

    /* Ring */
    Item {
        visible: zone.shape === "ring"
        anchors.horizontalCenter: parent.horizontalCenter
        width: 170; height: 170
        Rectangle { anchors.centerIn: parent; width: 112; height: 112; radius: 56; color: "#0C0C11"; border.color: theme.line }
        Repeater {
            model: zone.shape === "ring" ? zone.count : 0
            Rectangle {
                readonly property real a: 2 * Math.PI * index / zone.count - Math.PI / 2
                width: Math.max(6, Math.min(16, 420 / zone.count)); height: width; radius: width / 2
                x: 85 + Math.cos(a) * 72 - width / 2
                y: 85 + Math.sin(a) * 72 - height / 2
                color: zone.led(index)
                border.color: Qt.rgba(1, 1, 1, 0.10)
            }
        }
    }

    /* Grid (keyboards, panels) */
    Grid {
        id: grid
        visible: zone.shape === "matrix"
        readonly property int cols: zone.info && zone.info.w ? zone.info.w : 1
        readonly property real cell: Math.max(8, Math.min(26, (zone.width - (cols - 1) * 4) / cols))
        columns: cols
        spacing: 4
        Repeater {
            model: zone.shape === "matrix" && zone.info.map ? zone.info.map : []
            Rectangle {
                width: grid.cell; height: grid.cell; radius: grid.cell * 0.22
                color: modelData >= 0 ? zone.led(modelData) : "transparent"
                border.color: modelData >= 0 ? Qt.rgba(1, 1, 1, 0.10) : "transparent"
            }
        }
    }

    /* Single */
    Rectangle {
        visible: zone.shape === "single"
        width: 48; height: 48; radius: 24
        color: zone.led(0)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        Rectangle { anchors.centerIn: parent; width: 64; height: 64; radius: 32; z: -1; color: zone.led(0); opacity: 0.18 }
    }
}
