import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Tabs in one bar, the open one lit; small: a choice inside a form.
   options: [{ text, value, icon }], the icon only where there is one */
Item {
    id: seg
    property var options: []
    property var current
    property bool small: false
    property real wide: small ? 0 : px(138)     /* the least a tab takes */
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
    implicitHeight: small ? px(38) : px(51)
    implicitWidth: {
        var sum = 0
        for(var i = 0; i < tabs.count; i++) sum += tabs.itemAt(i) ? tabs.itemAt(i).natural : 0
        return sum
    }
    Layout.fillWidth: !small; Layout.minimumWidth: 0; Layout.maximumWidth: implicitWidth
    opacity: enabled ? 1 : 0.4

    Surface { look: SurfaceArt.Field }
    Row {
        id: row
        Repeater {
            id: tabs
            model: seg.options
            Item {
                id: tab
                readonly property bool active: seg.current === modelData.value
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData.text
                Accessible.selectable: true
                Accessible.selected: active
                Accessible.onPressAction: seg.picked(modelData.value)
                height: seg.height
                readonly property real natural: Math.max(seg.wide, label.implicitWidth + (modelData.icon ? px(45) : 0) + (seg.small ? px(26) : px(44)))
                width: natural * (seg.implicitWidth > 0 ? Math.min(1, seg.width / seg.implicitWidth) : 1)
                Rectangle { visible: index > 0 && !tab.active && seg.chosen !== index - 1; width: 1; height: parent.height - px(22); anchors.verticalCenter: parent.verticalCenter; color: theme.line }
                Surface { visible: opacity > 0; opacity: tab.active ? 1 : 0; look: SurfaceArt.Bright; Behavior on opacity { NumberAnimation { duration: theme.move } } }
                Icon { visible: modelData.icon !== undefined; anchors.right: label.left; anchors.rightMargin: px(12); anchors.verticalCenter: parent.verticalCenter; path: modelData.icon || ""; size: px(31); stroke: 1.5; color: theme.text }
                Text { id: label; anchors.centerIn: parent; anchors.horizontalCenterOffset: modelData.icon ? px(22) : 0; width: Math.min(implicitWidth, tab.width - px(modelData.icon ? 55 : 10)); elide: Text.ElideRight; text: modelData.text; color: tab.active || m.containsMouse ? theme.text : theme.soft; font.family: theme.body; font.pixelSize: seg.small ? theme.fontText : theme.fontHead; font.weight: Font.DemiBold }
                MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: seg.picked(modelData.value) }
            }
        }
    }

    FocusRing { round: theme.r }
}
