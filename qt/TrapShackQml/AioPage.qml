import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* AIO Display: the cooler as it looks with what you are choosing on its
   screen, how the screen sits, and what to put on it */
ScrollPage {
    id: page
    objectName: "aioPage"
    ScreenDesk { id: desk; parent: page.parent || page; devices: root.aios; active: root.page === "aio" }

    property string shown: ""
    /* The open tab: what the screen shows, until another is picked */
    readonly property string tab: shown !== "" ? shown : desk.tab === "file" ? "media" : desk.tab === "face" && desk.face === "custom" ? "custom" : "layouts"
    readonly property bool editing: desk.hasScreen && tab === "custom" && !desk.pick
    readonly property bool placing: desk.hasScreen && (tab === "media" || desk.pick !== null)
    readonly property var deskRef: desk
    /* Liquid and pump only where something reads them */
    readonly property var faces: screens.faces.filter(function(f) { return f.id !== "custom" && (f.id !== "cooler" || screens.cooling) })
                                              .map(function(f) { return { text: f.title, value: f.id } })
    readonly property var layouts: faces.concat([{ text: "Custom", value: "custom" }, { text: "Built-in", value: "" }])
    readonly property var inTab: tab === "monitors" ? faces.filter(function(f) { return f.value !== "logo" && f.value !== "clock" })
                                                    : layouts
    function open(v) {
        shown = v
        if(v === "custom") desk.look("face", "custom")
        else if(v === "media") desk.look("file", "")
        else desk.settled()
    }
    /* Under the stage: the tabs, then what the open one has */
    readonly property real under: (tabs.visible ? tabs.implicitHeight + spacing : 0) + (strip.visible ? strip.implicitHeight + spacing : 0)
                                + (shelf.visible ? shelf.implicitHeight + spacing : 0) + (applies.visible ? applies.implicitHeight + spacing : 0)

    EmptyState {
        visible: !screens.reachable
        icon: icons.alert
        title: "The background service isn't running"
        text: "Coolers are run by TrapShack's background service, so they keep going with the app closed. Turn it on in Settings."
        action: "Open Settings"
        onActed: root.openSettings("service")
    }
    EmptyState {
        visible: screens.reachable && desk.cooler === null
        icon: icons.cooler
        title: "No AIO cooler found"
        text: "TrapShack runs the Ryujin III family today, and more are on the way. Plugged one in just now? It shows up within 30 seconds."
    }

    ScreenNotice { desk: page.deskRef }

    RowLayout {
        id: stage
        visible: desk.cooler !== null
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(320, side.least, page.room - y - page.under)
        spacing: theme.gap
        Card {
            visible: !page.placing && !page.editing
            Layout.fillWidth: true; Layout.fillHeight: true
            look: SurfaceArt.Scene
            HardwarePicture {
                /* The hoses run off the top of the card */
                x: 1; y: 1; width: parent.width - 2; height: Math.min(parent.height - 2, width / 1.5)
                model: "cooler"; screen: desk.cooler; source: desk.source; tick: desk.tick
            }
        }
        ScreenMedia { visible: page.placing; desk: page.deskRef; Layout.fillHeight: true }
        Loader {
            id: editor
            Layout.fillWidth: true; Layout.fillHeight: true
            active: page.editing
            visible: active
            sourceComponent: LayoutEditor { desk: page.deskRef; key: desk.key }
        }
        LayoutPanel { id: side; Layout.preferredWidth: page.width < 860 ? 268 : 312; Layout.fillHeight: true; desk: page.deskRef; faces: page.layouts; editor: editor.item }
    }

    Segmented {
        id: tabs
        visible: desk.hasScreen
        wide: Math.min(168, (page.width - 8) / 4)
        options: [ { text: "Layouts", value: "layouts" }, { text: "Media", value: "media" }, { text: "System Monitors", value: "monitors" }, { text: "Custom", value: "custom" } ]
        current: page.tab
        onPicked: (v) => page.open(v)
    }
    ScreenCarousel { id: strip; visible: desk.hasScreen && !page.editing && !page.placing; desk: page.deskRef; faces: page.inTab }
    WidgetShelf { id: shelf; implicitHeight: strip.implicitHeight; visible: page.editing; editor: editor.item }
    ScreenApply { id: applies; visible: desk.hasScreen && !page.placing; desk: page.deskRef }
}
