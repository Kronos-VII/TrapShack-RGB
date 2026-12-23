import QtQuick
import QtQuick.Layouts

/* The top of a panel: its name, what belongs to all of it on the right, and
   a fine line under both */
Item {
    id: head
    property alias text: name.text
    property alias icon: name.icon
    property alias size: name.size
    property alias aside: name.aside
    property bool line: true
    default property alias tools: slot.data
    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
    height: px(51)
    Heading { id: name; x: px(22); y: px(11) }
    RowLayout { id: slot; anchors.right: parent.right; anchors.rightMargin: px(18); y: px(26) - height / 2; spacing: px(10) }
    Rectangle {
        visible: head.line
        anchors.bottom: parent.bottom; x: px(16); width: parent.width - px(32); height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0) }
            GradientStop { position: 0.2; color: Qt.rgba(1, 1, 1, 0.16) }
            GradientStop { position: 0.8; color: Qt.rgba(1, 1, 1, 0.16) }
            GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0) }
        }
    }
}
