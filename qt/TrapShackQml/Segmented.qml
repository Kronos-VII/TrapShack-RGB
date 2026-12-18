import QtQuick
import QtQuick.Layouts

/* Pill segmented control. options: [{ text, value }] */
Rectangle {
    id: seg
    property var options: []
    property var current
    signal picked(var value)

    /* Keyboard: one Tab stop, the arrow keys move between the choices */
    readonly property int chosen: options.findIndex(function(o) { return o.value === current })
    function step(by) {
        var next = Math.max(0, Math.min(options.length - 1, chosen + by))
        if(next !== chosen && options.length > 0) picked(options[next].value)
    }
    activeFocusOnTab: visible && enabled
    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Accessible.role: Accessible.PageTabList
    Accessible.name: chosen >= 0 ? options[chosen].text : ""
    implicitHeight: 36
    implicitWidth: row.implicitWidth + 6
    radius: theme.r
    color: "transparent"
    border.color: theme.line

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            model: seg.options
            Rectangle {
                readonly property bool active: seg.current === modelData.value
                implicitHeight: 30
                implicitWidth: label.implicitWidth + 28
                radius: theme.rSmall
                color: active ? Qt.rgba(1, 1, 1, 0.09) : (m.containsMouse ? theme.hover : "transparent")
                Behavior on color { ColorAnimation { duration: 100 } }
                Text { id: label; anchors.centerIn: parent; text: modelData.text; color: parent.active ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: seg.picked(modelData.value) }
            }
        }
    }

    FocusRing { round: theme.r }
}
