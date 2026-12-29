import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* AIO Display: the cooler with its screen as it will be, how the screen
   sits, what is on it, and what to put on it */
ScrollPage {
    id: page
    objectName: "aioPage"
    readonly property real footButtons: desk.hasScreen ? px(42) : 0      /* messages stay above them */
    spacing: px(14)
    readonly property var deskRef: desk
    readonly property var editRef: draft
    readonly property bool narrow: width < px(1180)
    /* What a window taller than the design leaves over: half to the cooler, half to the tools under it */
    readonly property real spare: narrow ? 0 : Math.max(0, Math.min(px(300), room - px(288) - px(152) - px(148) - px(42) - spacing * 3 - 1 - (notice.visible ? notice.height + spacing : 0)))
    ScreenDesk { id: desk; parent: page.parent || page; devices: root.aios; active: root.page === "aio" }
    LayoutDraft { id: draft; startChosen: true; parent: page.parent || page; desk: page.deskRef }
    ScreenSheets { id: sheets; desk: page.deskRef; ed: page.editRef }

    EmptyState {
        visible: !screens.reachable
        Layout.minimumHeight: page.room - 1
        icon: icons.alert
        title: "The background service isn't running"
        text: "Coolers are run by TrapShack's background service, so they keep going with the app closed. Turn it on in Settings."
        action: "Open Settings"
        onActed: root.openSettings("service")
    }
    EmptyState {
        visible: screens.reachable && desk.cooler === null
        Layout.minimumHeight: page.room - 1
        icon: icons.cooler
        title: "No AIO cooler found"
        text: "TrapShack runs the Ryujin III family today, and more are on the way. Plugged one in just now? It shows up within 30 seconds."
    }

    ScreenNotice { id: notice; desk: page.deskRef }

    GridLayout {
        visible: desk.cooler !== null
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 3
        columnSpacing: px(18); rowSpacing: page.spacing

        Item {
            Layout.columnSpan: page.narrow ? 2 : 1
            Layout.fillWidth: true; Layout.preferredWidth: 692
            implicitHeight: px(288) + page.spare * 0.5
            Item {
                anchors.fill: parent
                clip: true                      /* the hoses run off the side */
                ShellArt { anchors.fill: parent; part: ShellArt.Stage; accent: theme.bright; unit: root.unit; radius: theme.rHero }
                HardwarePicture {
                    id: pump
                    width: Math.min(parent.width + px(20), (parent.height - px(6)) * 1400 / 746); height: width * 746 / 1400
                    x: parent.width - width + px(14); y: parent.height - height
                    model: "pump"; screen: desk.cooler; source: desk.source; tick: desk.tick
                    ScreenStage { anchors.fill: parent; visible: desk.hasScreen; quiet: true; desk: page.deskRef; ed: page.editRef }
                }
            }
            Card { anchors.fill: parent; look: SurfaceArt.Frame }
            PickOne {
                visible: root.aios.length > 1
                x: px(14); y: px(14); implicitWidth: px(140); implicitHeight: px(36)
                name: "Which cooler"
                options: root.aios.map(function(c) { return { text: root.aioName(c.key), value: c.key } }); value: desk.key
                onChose: (v) => desk.selKey = v
            }
        }
        /* In a small window right under the cooler, so it is seen without scrolling */
        Item { id: under; visible: page.narrow && desk.hasScreen; Layout.columnSpan: 2; Layout.fillWidth: true; implicitHeight: px(148) }
        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 286; Layout.fillHeight: true
            implicitHeight: px(288)
            PanelHead {
                id: how
                text: "Display Settings"; icon: icons.settings
                Btn { icon: icons.sliders; iconSize: px(22); variant: "ghost"; implicitWidth: px(30); implicitHeight: px(32); tip: "All settings of this display"; onClicked: sheets.settings() }
            }
            ScreenSettings { x: px(20); y: how.height + px(4); width: parent.width - px(34); brief: true; desk: page.deskRef }
        }
        LayerList {
            Layout.fillWidth: true; Layout.preferredWidth: 336; Layout.fillHeight: true
            implicitHeight: px(288)
            desk: page.deskRef; ed: page.editRef
        }
    }

    GridLayout {
        visible: desk.hasScreen
        Layout.fillWidth: true
        columns: page.narrow ? 1 : 2
        columnSpacing: px(18); rowSpacing: page.spacing
        TemplateStrip { Layout.fillWidth: true; Layout.preferredWidth: 797; implicitHeight: px(152) + page.spare * 0.25; dots: true; desk: page.deskRef; ed: page.editRef }
        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 533
            implicitHeight: px(152) + page.spare * 0.25
            PanelHead { id: add; text: "Add Readings & Text"; icon: icons.plusRound }
            RowLayout {
                x: px(32); y: add.height + px(5); width: parent.width - px(54); height: parent.height - y - px(16)
                spacing: px(13)
                Tile { title: "Sensor"; icon: icons.gauge; enabled: !draft.full; onClicked: draft.add("cpu_temp", "number") }
                Tile { title: "Text"; icon: icons.letters; enabled: !draft.full; onClicked: draft.add("text") }
                Tile { title: "Clock"; icon: icons.clock; enabled: !draft.full; onClicked: draft.add("time", "number") }
                Tile { title: "Graph"; icon: icons.bars; enabled: !draft.full; onClicked: draft.add("cpu_load", "graph") }
            }
        }
    }
    GridLayout {
        visible: desk.hasScreen
        Layout.fillWidth: true
        columns: page.narrow ? 1 : 2
        columnSpacing: px(18); rowSpacing: page.spacing
        Item { id: beside; visible: !page.narrow; Layout.fillWidth: true; Layout.preferredWidth: 687; implicitHeight: px(148) + page.spare * 0.25 }
        ElementBar { Layout.fillWidth: true; Layout.preferredWidth: 646; implicitHeight: px(148) + page.spare * 0.25; desk: page.deskRef; ed: page.editRef; onMore: sheets.part() }
    }

    ScreenFoot {
        visible: desk.hasScreen
        desk: page.deskRef; ed: page.editRef
        onPreview: sheets.preview(); onSave: sheets.save()
    }

    MediaStrip { parent: page.narrow ? under : beside; anchors.fill: parent; group: "gifs"; desk: page.deskRef; ed: page.editRef }

    component Tile: PartTile { Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13) }
}
