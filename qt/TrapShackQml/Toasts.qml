import QtQuick

/* Short confirmations, and what went wrong: they drop in under the profile list, clear of the
   buttons a page has at its foot, and fade. A click goes through them */
Item {
    id: toasts
    width: Math.min(px(500), parent.width - px(61)); height: px(320)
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
        spacing: px(10)
        interactive: false
        model: items
        add: Transition { NumberAnimation { properties: "opacity"; from: 0; to: 1; duration: theme.move } NumberAnimation { properties: "x"; from: px(40); duration: theme.move; easing.type: Easing.OutCubic } }
        displaced: Transition { NumberAnimation { properties: "y"; duration: theme.move; easing.type: Easing.OutCubic } }
        remove: Transition { NumberAnimation { properties: "opacity"; to: 0; duration: theme.move } }
        delegate: Item {
            width: ListView.view.width; height: box.height + px(5)
            Rectangle {
                id: box
                height: Math.max(px(51), words.height + px(26)); radius: theme.r
                width: parent.width
                color: Qt.alpha(theme.bg2, 0.97)
                border.color: theme.lineHi
                Rectangle {
                    x: px(20); anchors.verticalCenter: parent.verticalCenter
                    width: px(26); height: px(26); radius: theme.r
                    color: theme.lift
                    Icon { anchors.centerIn: parent; path: model.bad ? icons.alert : icons.check; size: model.bad ? px(18) : px(15); stroke: 2.2; color: model.bad ? theme.warn : theme.text }
                }
                Text {
                    id: words
                    x: px(59); anchors.verticalCenter: parent.verticalCenter
                    width: box.width - x - px(20)
                    wrapMode: Text.WordWrap
                    text: model.text; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium
                }
            }
            Timer { running: true; interval: model.bad ? 6000 : 2600; onTriggered: { for(var i = 0; i < items.count; i++) if(items.get(i).serial === model.serial) { items.remove(i); break } } }
        }
    }
}
