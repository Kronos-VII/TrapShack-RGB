import QtQuick
import QtQuick.Layouts

/* Short confirmations that slide up near the foot of the window and fade */
Item {
    id: toasts
    width: 520; height: 140
    ListModel { id: items }
    property int made: 0

    Connections {
        target: app
        function onToast(text) {
            /* The same message twice in a row shows once */
            for(var i = 0; i < items.count; i++) if(items.get(i).text === text) return
            items.append({ text: text, serial: ++made })
            if(items.count > 3) items.remove(0)
        }
    }

    ListView {
        anchors.fill: parent
        verticalLayoutDirection: ListView.BottomToTop
        spacing: 8
        interactive: false
        model: items
        add: Transition { NumberAnimation { properties: "opacity"; from: 0; to: 1; duration: 200 } NumberAnimation { properties: "y"; from: 40; duration: 260; easing.type: Easing.OutCubic } }
        displaced: Transition { NumberAnimation { properties: "y"; duration: 200; easing.type: Easing.OutCubic } }
        remove: Transition { NumberAnimation { properties: "opacity"; to: 0; duration: 220 } }
        delegate: Item {
            width: ListView.view.width; height: 44
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                height: 40; radius: theme.r
                width: row.implicitWidth + 32
                color: Qt.rgba(0.09, 0.09, 0.11, 0.96)
                border.color: theme.lineHi
                RowLayout {
                    id: row
                    anchors.centerIn: parent
                    spacing: 10
                    Rectangle {
                        width: 20; height: 20; radius: theme.r
                        color: theme.bg2
                        Icon { anchors.centerIn: parent; path: icons.check; size: 12; stroke: 2.2; color: theme.text }
                    }
                    Text { text: model.text; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                }
            }
            Timer { running: true; interval: 2600; onTriggered: { for(var i = 0; i < items.count; i++) if(items.get(i).serial === model.serial) { items.remove(i); break } } }
        }
    }
}
