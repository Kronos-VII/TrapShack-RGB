import QtQuick

/* A bit of a chart's line beside its name: { color, dashed } */
Item {
    id: key
    property var line
    implicitWidth: 16; implicitHeight: 4
    Rectangle { visible: !key.line.dashed; anchors.fill: parent; radius: 2; color: key.line.color }
    Row {
        visible: key.line.dashed === true
        spacing: 4
        Repeater { model: 2; Rectangle { width: 6; height: 4; radius: 2; color: key.line.color } }
    }
}
