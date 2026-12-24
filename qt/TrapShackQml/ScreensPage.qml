import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Temperature Display: draw the layout of the screen in the case on the
   canvas, from the library beside it or a template */
ScrollPage {
    id: page
    objectName: "screensPage"
    readonly property var deskRef: desk
    readonly property var editRef: draft
    readonly property real gap: px(14)
    readonly property real strips: px(236)
    readonly property real tall: Math.max(px(430), room - strips - px(58) - gap * 2 - 1 - (notice.visible ? notice.height + spacing : 0))
    spacing: gap
    ScreenDesk { id: desk; parent: page.parent || page; devices: root.bars; active: root.page === "screens" }
    LayoutDraft { id: draft; parent: page.parent || page; startChosen: true; desk: page.deskRef }
    ScreenSheets { id: sheets; desk: page.deskRef; ed: page.editRef }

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

    ScreenNotice { id: notice; desk: page.deskRef }

    RowLayout {
        visible: desk.cooler !== null
        Layout.fillWidth: true
        spacing: page.gap
        ColumnLayout {
            Layout.fillWidth: true
            spacing: page.gap
            RowLayout {
                Layout.fillWidth: true; Layout.preferredHeight: page.tall; Layout.maximumHeight: page.tall
                spacing: page.gap
                Card {
                    Layout.preferredWidth: px(230); Layout.fillHeight: true
                    PanelHead { id: shelf; text: "Widget Library"; icon: icons.layers; size: px(21) }
                    GridLayout {
                        x: px(16); y: shelf.height + px(12); width: parent.width - px(28); height: Math.min(parent.height - y - px(12), px(520))
                        columns: 2; columnSpacing: px(9); rowSpacing: px(9)
                        Repeater {
                            model: [
                                { title: "Temperature", icon: icons.temp, kind: "cpu_temp", look: "card" },
                                { title: "Usage", icon: icons.gauge, kind: "cpu_load", look: "ring" },
                                { title: "Clock", icon: icons.clock, kind: "time" },
                                { title: "Image", icon: icons.picture, tip: "A picture behind the widgets" },
                                { title: "GIF", icon: icons.gif, tip: "A GIF that plays behind the widgets" },
                                { title: "Text", icon: icons.letters, kind: "text" },
                                { title: "Graph", icon: icons.bars, kind: "cpu_load", look: "graph" },
                                screens.cooling ? { title: "Fan Speed", icon: icons.fan, kind: "fan" } : { title: "CPU", icon: icons.cpu, kind: "cpu", tip: "Its usage and temperature in one line" },
                                screens.cooling ? { title: "Pump Speed", icon: icons.gauge, kind: "pump" } : { title: "GPU", icon: icons.gpu, kind: "gpu", tip: "Its usage and temperature in one line" },
                                { title: "Logo", icon: icons.logo, kind: "wordmark" }
                            ]
                            PartTile {
                                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: px(13)
                                title: modelData.title; icon: modelData.icon; tip: modelData.tip || ""
                                enabled: !modelData.kind || !draft.full
                                on: draft.one !== null && modelData.kind !== undefined && (modelData.look === "graph" ? draft.one.style === "graph"
                                    : draft.one.style !== "graph" && draft.group !== null && draft.group.kinds.indexOf(modelData.kind) >= 0 && (!draft.group.add || modelData.kind !== "gpu" || draft.one.kind === "gpu"))
                                onClicked: if(modelData.kind) draft.add(modelData.kind, modelData.look); else desk.pickFile(screens.browse(modelData.title === "GIF" ? "gif" : "picture"), true)
                            }
                        }
                    }
                }
                CanvasEditor { id: canvas; Layout.fillWidth: true; Layout.fillHeight: true; desk: page.deskRef; ed: page.editRef; gridShown: grid.on }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: page.width < px(1100) ? 1 : 2; columnSpacing: page.gap; rowSpacing: page.gap
                TemplateStrip { Layout.fillWidth: true; Layout.preferredWidth: 598; implicitHeight: page.strips; below: true; group: "system"; desk: page.deskRef; ed: page.editRef }
                MediaStrip { Layout.fillWidth: true; Layout.preferredWidth: 454; implicitHeight: page.strips; below: true; desk: page.deskRef; ed: page.editRef }
            }
        }
        Card {
            Layout.preferredWidth: px(275); Layout.fillHeight: true
            look: SurfaceArt.PanelLit
            PanelHead { id: props; text: desk.pick ? "Your Image" : draft.one ? "Properties" : "Display Settings"; icon: icons.sliders }
            Flickable {
                id: flick
                x: px(10); y: props.height + px(3); width: parent.width - px(20); height: parent.height - y - px(8)
                contentHeight: form.implicitHeight; clip: true
                interactive: contentHeight > height + 1
                boundsBehavior: Flickable.StopAtBounds
                onContentHeightChanged: returnToBounds()
                ColumnLayout {
                    id: form
                    width: flick.width
                    spacing: px(7)
                    Text {
                        visible: desk.pick !== null
                        Layout.fillWidth: true; Layout.margins: px(8); wrapMode: Text.WordWrap
                        text: desk.pick ? desk.pick.detail + (desk.pick.gif ? ", at a speed it can show" : "") + ". Drag it on the canvas to move it, scroll to zoom." : ""
                        color: theme.text2; font.family: theme.body; font.pixelSize: px(16)
                    }
                    WidgetForm { visible: draft.one !== null && !desk.pick; Layout.fillWidth: true; desk: page.deskRef; ed: page.editRef }
                    ScreenSettings { visible: draft.one === null && !desk.pick; Layout.fillWidth: true; Layout.margins: px(8); brief: true; desk: page.deskRef }
                    Text { visible: draft.one === null && !desk.pick; Layout.fillWidth: true; Layout.margins: px(8); wrapMode: Text.WordWrap; text: "Click a widget on the canvas to change it. Drag one and it snaps into line."; color: theme.text2; font.family: theme.body; font.pixelSize: px(16) }
                    Card {
                        visible: !desk.pick
                        Layout.fillWidth: true; implicitHeight: px(42)
                        look: SurfaceArt.Tile; hovered: am.containsMouse
                        Icon { x: px(12); anchors.verticalCenter: parent.verticalCenter; path: icons.settings; size: px(25); stroke: 1.6; color: theme.text }
                        Text { x: px(46); anchors.verticalCenter: parent.verticalCenter; text: "Advanced"; color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
                        Icon { anchors.right: parent.right; anchors.rightMargin: px(8); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(20); stroke: 2; color: theme.text }
                        Clickable { id: am; name: "Advanced: all settings of this display"; round: theme.rTile; anchors.fill: parent; onClicked: sheets.settings() }
                    }
                }
            }
        }
    }

    Card {
        visible: desk.cooler !== null
        Layout.fillWidth: true; implicitHeight: px(58)
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: px(18); anchors.rightMargin: px(10)
            spacing: px(12)
            Icon { path: icons.screen; size: px(30); stroke: 1.5; color: theme.text }
            Text { text: "Display"; color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
            PickOne {
                Layout.preferredWidth: px(258); Layout.leftMargin: px(8); implicitHeight: px(38)
                name: "Which display"
                options: root.bars.map(function(c, i) { return { text: (root.bars.length > 1 ? "Display " + (i + 1) : "Temp Display") + " (" + root.screenSize(c) + ")", value: c.key } }); value: desk.key
                onChose: (v) => desk.selKey = v
            }
            Rectangle { Layout.leftMargin: px(4); implicitWidth: 1; implicitHeight: px(34); color: theme.line }
            Tick { id: live; text: "Live Preview"; on: desk.live; tip: "The preview follows your readings, once a second"; onClicked: desk.live = !desk.live }
            Tick { id: grid; property bool shown: false; text: "Show Grid"; on: shown; onClicked: shown = !shown }
            Tick { text: "Snap to Grid"; on: draft.grid; tip: "Otherwise widgets snap to each other and the middle"; onClicked: draft.grid = !draft.grid }
            Item { Layout.fillWidth: true }
            Btn { text: "Preview"; icon: icons.playPlain; iconSize: px(22); implicitWidth: px(134); implicitHeight: px(40); onClicked: sheets.preview() }
            Btn { text: "Save"; icon: icons.save; iconSize: px(24); implicitWidth: px(120); implicitHeight: px(40); tip: "Keep it as a template of your own"; enabled: desk.tab === "face" && !desk.pick; onClicked: sheets.save() }
            Btn { text: "Apply"; icon: icons.check; iconSize: px(24); variant: "primary"; implicitWidth: px(132); implicitHeight: px(40); enabled: desk.sendable; onClicked: desk.apply() }
        }
    }

    component Tick: Item {
        id: tick
        property string text
        property string tip: ""
        property bool on
        signal clicked()
        implicitWidth: words.x + words.implicitWidth + px(8); implicitHeight: px(38)
        CheckMark { x: px(4); anchors.verticalCenter: parent.verticalCenter; on: tick.on }
        Text { id: words; x: px(37); anchors.verticalCenter: parent.verticalCenter; text: tick.text; color: theme.text; font.family: theme.body; font.pixelSize: px(16) }
        Clickable { id: cm; name: tick.text; round: theme.rSmall; anchors.fill: parent; onClicked: tick.clicked(); Accessible.role: Accessible.CheckBox; Accessible.checkable: true; Accessible.checked: tick.on }
        Tip { visible: tick.tip !== "" && cm.containsMouse; text: tick.tip }
    }
}
