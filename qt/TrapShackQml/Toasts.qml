import QtQuick

/* Short confirmations, and what went wrong, that slide up near the foot of the window and fade */
Item {
    id: toasts
    width: Math.min(620, parent.width - 48); height: 190
    ListModel { id: items }
    property int made: 0

    function show(text, bad) {
        /* The same message twice in a row shows once */
        for(var i = 0; i < items.count; i++) if(items.get(i).text === text) return
        items.append({ text: text, bad: bad, serial: ++made })
        if(items.count > 3) items.remove(0)
    }
    Connections {
        target: app
        function onToast(text) { toasts.show(text, false) }
        function onProblem(text) { toasts.show(text, true) }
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
            width: ListView.view.width; height: box.height + 4
            Rectangle {
                id: box
                anchors.horizontalCenter: parent.horizontalCenter
                height: Math.max(40, words.height + 20); radius: theme.r
                width: words.x + words.width + 16
                color: Qt.rgba(0.09, 0.09, 0.11, 0.96)
                border.color: theme.lineHi
                Rectangle {
                    x: 16; anchors.verticalCenter: parent.verticalCenter
                    width: 20; height: 20; radius: theme.r
                    color: theme.bg2
                    Icon { anchors.centerIn: parent; path: model.bad ? icons.alert : icons.check; size: model.bad ? 14 : 12; stroke: 2.2; color: model.bad ? theme.warn : theme.text }
                }
                Text {
                    id: words
                    x: 46; anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, toasts.width - 62)
                    wrapMode: Text.WordWrap
                    text: model.text; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.Medium
                }
            }
            Timer { running: true; interval: model.bad ? 6000 : 2600; onTriggered: { for(var i = 0; i < items.count; i++) if(items.get(i).serial === model.serial) { items.remove(i); break } } }
        }
    }
}
