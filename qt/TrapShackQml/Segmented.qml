import QtQuick
import QtQuick.Layouts

/* Pill segmented control. options: [{ text, value }] */
Rectangle {
    id: seg
    property var options: []
    property var current
    signal picked(var value)
    implicitHeight: 40
    implicitWidth: row.implicitWidth + 8
    radius: 13
    color: Qt.rgba(1, 1, 1, 0.05)
    border.color: theme.line

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            model: seg.options
            Rectangle {
                readonly property bool active: seg.current === modelData.value
                implicitHeight: 32
                implicitWidth: label.implicitWidth + 30
                radius: 10
                color: active ? Qt.rgba(1, 1, 1, 0.11) : (m.containsMouse ? Qt.rgba(1, 1, 1, 0.045) : "transparent")
                border.color: active ? Qt.rgba(1, 1, 1, 0.10) : "transparent"
                Behavior on color { ColorAnimation { duration: 140 } }
                Text { id: label; anchors.centerIn: parent; text: modelData.text; color: parent.active ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: seg.picked(modelData.value) }
            }
        }
    }
}
