import QtQuick

/* The colour of a chart's line beside its name: { color, dashed } */
Item {
    id: key
    property var line
    implicitWidth: px(17); implicitHeight: px(17)
    Rectangle { visible: !key.line.dashed; anchors.fill: parent; radius: px(4); color: key.line.color }
    Column {
        visible: key.line.dashed === true
        spacing: px(3)
        Repeater { model: 2; Rectangle { width: key.width; height: px(7); radius: px(2); color: key.line.color } }
    }
}
