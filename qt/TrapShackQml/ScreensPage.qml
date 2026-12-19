import QtQuick
import QtQuick.Layouts

/* Temperature Display: the screen in the case. Draw its layout on the canvas,
   start from a ready-made one, or give it a picture or GIF */
ScrollPage {
    id: page
    spacing: 14
    objectName: "screensPage"
    readonly property var deskRef: desk
    ScreenDesk { id: desk; parent: page.parent || page; devices: root.bars; active: root.page === "screens" }

    property string shown: ""
    /* The open tab: what the screen shows, until another is picked */
    readonly property string tab: desk.pick ? "media" : shown !== "" ? shown : desk.tab === "file" ? "media" : desk.tab === "face" && desk.face === "custom" ? "canvas" : "templates"
    function open(v) {
        shown = v
        if(v === "canvas") desk.look("face", "custom")
        else if(v === "media") desk.look("file", "")
        else desk.settled()
    }
    readonly property var faces: screens.faces.filter(function(f) { return f.id !== "custom" && (f.id !== "cooler" || screens.cooling) })
                                              .map(function(f) { return { text: f.title, value: f.id } }).concat([{ text: "Off", value: "" }])

    EmptyState {
        visible: !screens.reachable
        icon: icons.alert
        title: "The background service isn't running"
        text: "Screens are run by TrapShack's background service, so they keep going with the app closed. Turn it on in Settings."
        action: "Open Settings"
        onActed: root.openSettings("service")
    }
    EmptyState {
        visible: screens.reachable && desk.cooler === null
        icon: icons.barscreen
        title: "No temperature display found"
        text: "TrapShack runs the Turzx 8.8\" screen today, and more are on the way. Plugged one in just now? It shows up within 30 seconds."
    }

    ScreenNotice { desk: page.deskRef }

    RowLayout {
        id: work
        visible: desk.cooler !== null
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(540, side.least, page.room - y)
        spacing: 16

        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 14
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Segmented {
                    wide: page.width < 900 ? 96 : 108
                    options: [ { text: "Canvas", value: "canvas" }, { text: "Templates", value: "templates" }, { text: "Media", value: "media" } ]
                    current: page.tab
                    onPicked: (v) => page.open(v)
                }
                Item { Layout.fillWidth: true }
                Text { visible: page.width > 900; text: "Display:"; color: theme.soft; font.family: theme.body; font.pixelSize: 14 }
                Dropdown {
                    Layout.preferredWidth: 184; Layout.minimumWidth: 110; Layout.fillWidth: page.width < 900
                    Accessible.name: "Which display"
                    readonly property int at: Math.max(0, root.bars.findIndex(function(c) { return c.key === desk.key }))
                    model: root.bars.map(function(c) { return { text: "Panel (" + root.screenSize(c) + ")", value: c.key } })
                    currentIndex: at
                    onActivated: (i) => { desk.selKey = model[i].value; currentIndex = Qt.binding(function() { return at }) }
                }
                Dropdown {
                    id: zoom
                    visible: page.tab === "canvas"
                    implicitWidth: 100
                    Accessible.name: "Zoom"
                    model: [ { text: "100%", value: 1 }, { text: "150%", value: 1.5 }, { text: "200%", value: 2 }, { text: "300%", value: 3 } ]
                }
            }
            Loader {
                id: canvas
                Layout.fillWidth: true; Layout.fillHeight: true
                active: desk.cooler !== null && page.tab === "canvas"
                visible: active
                property int startWith: -1
                onLoaded: if(startWith >= 0) { item.startFrom(startWith); startWith = -1 }
                sourceComponent: LayoutEditor { desk: page.deskRef; key: desk.key; zoom: [1, 1.5, 2, 3][zoom.currentIndex] || 1 }
            }
            ScreenFaces {
                visible: page.tab === "templates"
                Layout.fillWidth: true; Layout.fillHeight: true
                desk: page.deskRef; list: page.faces
                onStartFrom: (i) => { canvas.startWith = i; page.open("canvas") }
            }
            ScreenMedia { visible: page.tab === "media"; Layout.fillHeight: true; desk: page.deskRef }
            WidgetShelf { visible: page.tab === "canvas"; editor: canvas.item }
            ScreenApply { visible: page.tab !== "media"; desk: page.deskRef }
        }
        LayoutPanel { id: side; Layout.preferredWidth: page.width < 900 ? 232 : 252; Layout.fillHeight: true; desk: page.deskRef; editor: canvas.item }
    }
}
