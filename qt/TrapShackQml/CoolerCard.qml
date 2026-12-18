import QtQuick
import QtQuick.Layouts

/* One cooler or screen on the Screens page */
Card {
    id: card
    property var cooler
    property var pick: null
    property int tick: 0
    property bool armouryRunning: false
    signal askControl()
    signal pauseArmoury(bool on)
    signal chooseFile(string file, bool behind)
    signal sendPick()
    signal dropPick()

    /* A newly chosen picture always starts out filling the screen */
    onPickChanged: { fit.fitChoice = "cover"; zoom.value = 1 }

    /* What is being looked at here; the screen keeps what it has until "Show on screen" */
    property string want: ""
    property string wantFace: ""
    readonly property string tab: pick ? (pick.behind ? "face" : "file") : want || mode
    readonly property string face: wantFace || cooler.face || "temps"
    readonly property bool waiting: !pick && (tab === "file" ? false : tab !== mode || (tab === "face" && (face !== cooler.face || (face === "custom" && unsent))))
    readonly property bool unsent: screens.revision >= 0 && screens.unsent(cooler.key)
    function settled() { want = ""; wantFace = "" }
    onCoolerChanged: if(want !== "" && want === mode && (mode !== "face" || face === cooler.face)) settled()
    function show() {
        if(tab === "builtin") screens.showBuiltIn(cooler.key)
        else if(face === "custom") screens.showLayout(cooler.key, app.accent)
        else screens.showFace(cooler.key, face, app.accent)
    }

    readonly property var r: cooler.reading || ({})
    readonly property bool ready: cooler.state === "ready"
    readonly property bool controlled: cooler.control === true
    /* A screen with no pump or fans, like the Turzx */
    readonly property bool screenOnly: cooler.pump_floor === undefined
    readonly property bool switchable: ready || controlled || cooler.state === "standby"
    readonly property bool verified: cooler.support === "verified"
    readonly property bool hasScreen: !!cooler.screen
    readonly property bool screenUsable: hasScreen && cooler.screen.available && ready && controlled
    readonly property string mode: cooler.mode === "picture" || cooler.mode === "gif" ? "file" : cooler.mode
    readonly property string status: cooler.state === "ready" ? "Firmware " + cooler.firmware
                                   : cooler.state === "standby" ? "Switched off here, so its own app can use it"
                                   : cooler.state === "no_access" && screenOnly ? "Another app is using it. Close the TURZX app, also next to the clock, and TrapShack takes over by itself"
                                   : cooler.state === "no_answer" ? "Not answering"
                                   : cooler.state === "unknown_firmware" ? "Firmware " + cooler.firmware + " is one TrapShack doesn't know, so it only watches"
                                   : "Windows wouldn't let TrapShack open it"
    /* As you look at it: a screen turned on its side is taller than wide */
    readonly property bool sideways: hasScreen && (cooler.turn || 0) % 180 !== 0
    readonly property int panelWidth: hasScreen ? (sideways ? cooler.screen.height : cooler.screen.width) : 320
    readonly property int panelHeight: hasScreen ? (sideways ? cooler.screen.width : cooler.screen.height) : 240
    /* A long bar gets the whole width, with its settings below */
    readonly property bool bar: panelWidth > 2 * panelHeight
    readonly property real previewScale: Math.min(0.75, (bar ? Math.max(200, col.width - 16) : 400) / panelWidth, 420 / panelHeight)

    /* The user's own layout is edited on the preview itself */
    readonly property bool editing: hasScreen && !pick && tab === "face" && face === "custom"
    readonly property string faceSource: "image://screens/face/" + face + "/" + cooler.key + "/" + String(app.accent).substring(1)
                                         + "/" + app.cpuTemp + "/" + app.gpuTemp + "/" + app.cpuLoad + "/" + app.gpuLoad
                                         + "/" + tick + "/" + panelWidth + cooler.fahrenheit + cooler.clock12 + "/" + screens.revision

    /* Its pump as Fan Control runs it, and the preset the pump and block fan share */
    readonly property var own: app.fans.filter(function(f) { return f.id.indexOf(cooler.key + ":") === 0 })
    readonly property var pump: own.find(function(f) { return f.pump }) || null
    readonly property string coolerPreset: !pump ? "" : own.every(function(f) { return f.mode === "preset" && f.preset === pump.preset }) ? pump.preset : "own"

    implicitHeight: col.implicitHeight + 44

    function number(v, unit) { return (v === undefined || v === null) ? "--" : String(Math.round(v)) + unit }

    ColumnLayout {
        id: col
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.margins: 22
        spacing: 18

        /* Name, tier, the switch */
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Rectangle {
                width: 44; height: 44; radius: theme.r
                color: "transparent"; border.color: theme.line
                Icon { anchors.centerIn: parent; path: card.screenOnly ? icons.screen : icons.cooler; size: 22; color: theme.text }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                RowLayout {
                    spacing: 10
                    Text { text: card.cooler.name; color: theme.text; font.family: theme.body; font.pixelSize: 16; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.maximumWidth: 420 }
                    Chip { text: card.verified ? "Verified" : "Experimental"; accent: card.verified }
                }
                Text { Layout.fillWidth: true; text: card.status; color: card.ready || card.cooler.state === "standby" ? theme.text2 : theme.warn; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
            }
            Text { text: "Control"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
            Toggle {
                name: "Control " + card.cooler.name
                checked: card.controlled
                opacity: card.switchable ? 1 : 0.4
                enabled: card.switchable
                onToggled: (on) => { if(on && !card.verified) card.askControl(); else screens.setControl(card.cooler.key, on) }
            }
        }

        /* Not answering: almost always another app holding it */
        Rectangle {
            visible: cooler.state === "no_answer" && !card.screenOnly
            Layout.fillWidth: true
            implicitHeight: noteRow.implicitHeight + 28
            radius: 14
            color: Qt.rgba(0.98, 0.75, 0.14, 0.07)
            border.color: Qt.rgba(0.98, 0.75, 0.14, 0.28)
            RowLayout {
                id: noteRow
                anchors.fill: parent; anchors.margins: 14
                spacing: 12
                Icon { path: icons.alert; size: 18; color: theme.warn; Layout.alignment: Qt.AlignTop }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: card.armouryRunning ? "Armoury Crate is running and is in the way of this cooler. Pause it and let TrapShack run the cooler instead: it comes back when you switch control off."
                                              : "The cooler isn't replying. If another cooler app is open, close it; TrapShack tries again every few seconds."
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                }
                Btn { visible: card.armouryRunning; text: "Pause Armoury Crate"; implicitHeight: 34; onClicked: { card.pauseArmoury(true); if(!card.controlled) card.askControl() } }
            }
        }

        /* Two programs setting one cooler */
        RowLayout {
            visible: card.controlled && !card.screenOnly
            Layout.fillWidth: true
            spacing: 14
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Pause Armoury Crate while TrapShack runs this cooler"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: "Otherwise it can take the screen and pump back. Its window stays closed and its lighting and fan settings wait meanwhile. Nothing is disabled: switch this off and its services start again. You may have to open its window yourself."
                    color: theme.text2; font.family: theme.body; font.pixelSize: 12
                }
            }
            Toggle { name: "Pause Armoury Crate while TrapShack runs this cooler"; checked: card.cooler.pause_armoury === true; onToggled: (on) => card.pauseArmoury(on) }
        }

        /* Readings */
        RowLayout {
            visible: card.ready && !card.screenOnly
            Layout.fillWidth: true
            spacing: 12
            Repeater {
                model: [
                    { k: "Liquid",    v: card.r.coolant !== undefined && card.r.coolant !== null ? card.r.coolant.toFixed(1) + "°C" : "--", d: "" },
                    { k: "Pump",      v: card.number(card.r.pump_rpm, " RPM"), d: card.r.pump_percent !== undefined && card.r.pump_percent !== null ? card.r.pump_percent + "%" : "" },
                    { k: "Block fan", v: card.number(card.r.fan_rpm, " RPM"),  d: card.r.fan_percent !== undefined && card.r.fan_percent !== null ? card.r.fan_percent + "%" : "" }
                ]
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 72; radius: theme.r
                    color: "transparent"; border.color: theme.line
                    ColumnLayout {
                        anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; anchors.leftMargin: 16
                        spacing: 2
                        Overline { text: modelData.k }
                        RowLayout {
                            spacing: 8
                            Text { text: modelData.v; color: theme.text; font.family: theme.mono; font.pixelSize: 22; font.weight: Font.Light }
                            Text { visible: modelData.d !== ""; text: modelData.d; color: theme.text3; font.family: theme.mono; font.pixelSize: 12 }
                        }
                    }
                }
            }
        }

        /* How it runs: the pump and block fan together */
        RowLayout {
            visible: card.ready && card.controlled && !card.screenOnly
            Layout.fillWidth: true
            spacing: 14
            Segmented {
                enabled: card.pump !== null
                opacity: enabled ? 1 : 0.5
                options: [ { text: "Quiet", value: "quiet" }, { text: "Balanced", value: "balanced" }, { text: "Performance", value: "performance" } ]
                current: card.coolerPreset
                onPicked: (v) => app.setCoolerPreset(card.cooler.key, v)
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: !card.pump ? "Waiting for Fan Control to pick this cooler up."
                    : card.coolerPreset === "quiet" ? "The slowest steady pump that still cools everything, and a near silent block fan."
                    : card.coolerPreset === "balanced" ? "A steady pump with flow to spare. The fan follows the liquid."
                    : card.coolerPreset === "performance" ? "More flow and an earlier fan for long, heavy loads. Short of full speed, which only adds noise and wear."
                    : card.coolerPreset === "full" ? "Full speed, like the rest of your fans. Pick a preset to give the cooler its own."
                    : "Your own settings from the Cooling page. Pick a preset to replace them."
                color: theme.text2; font.family: theme.body; font.pixelSize: 13
            }
            Btn { text: "Fine-tune"; tip: "Open it on the Cooling page"; implicitHeight: 34; onClicked: root.go("fans") }
        }

        Loader {
            Layout.fillWidth: true
            visible: active
            active: card.editing
            sourceComponent: LayoutEditor {
                cooler: card.cooler
                source: card.faceSource
                onBrowseBehind: card.chooseFile(screens.browse(), true)
                screenWidth: card.panelWidth; screenHeight: card.panelHeight
                zoom: card.bar ? Math.min(0.55, card.previewScale) : Math.min(1.5, (col.width - 16) / card.panelWidth, 480 / card.panelHeight)
            }
        }

        /* The screen */
        GridLayout {
            visible: card.hasScreen
            Layout.fillWidth: true
            columns: card.bar ? 1 : 2
            columnSpacing: 22; rowSpacing: 18

            Rectangle {
                id: frame
                visible: !card.editing
                Layout.alignment: Qt.AlignTop
                implicitWidth: Math.round(card.panelWidth * card.previewScale) + 16
                implicitHeight: Math.round(card.panelHeight * card.previewScale) + 16
                radius: card.hasScreen && card.cooler.screen.round ? width / 2 : 18
                color: theme.bg0
                border.color: drop.containsDrag ? theme.accent : theme.lineHi
                border.width: drop.containsDrag ? 2 : 1

                Image {
                    id: preview
                    anchors.centerIn: parent
                    width: Math.round(card.panelWidth * card.previewScale); height: Math.round(card.panelHeight * card.previewScale)
                    cache: false
                    smooth: true
                    source: card.pick ? "image://screens/chosen/" + card.cooler.key + "/" + screens.revision
                          : card.tab === "face" ? card.faceSource
                          : card.tab === "file" && card.mode === "file" && card.cooler.frame > 0 ? "image://screens/shown/" + card.cooler.key + "/" + screens.revision
                          : ""
                }
                /* A GIF about to be sent plays, where it will lie on the screen */
                Item {
                    anchors.fill: preview
                    visible: card.pick !== null
                    clip: true
                    AnimatedImage {
                        readonly property rect at: screens.revision >= 0 ? screens.placed(card.cooler.key) : Qt.rect(0, 0, 1, 1)
                        visible: card.pick !== null && card.pick.gif === true
                        x: at.x * parent.width; y: at.y * parent.height
                        width: at.width * parent.width; height: at.height * parent.height
                        playing: visible && root.inFront
                        source: visible ? card.pick.url : ""
                        cache: false
                    }
                    /* Drag to move it, scroll to zoom */
                    MouseArea {
                        property real lastX: 0
                        property real lastY: 0
                        anchors.fill: parent
                        preventStealing: true
                        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                        onPressed: (m) => { lastX = m.x; lastY = m.y }
                        onPositionChanged: (m) => { screens.move(card.cooler.key, (m.x - lastX) / width, (m.y - lastY) / height); lastX = m.x; lastY = m.y }
                        onWheel: (w) => { zoom.value = Math.max(1, Math.min(4, zoom.value + w.angleDelta.y / 1200)); screens.setZoom(card.cooler.key, zoom.value) }
                    }
                }
                Column {
                    visible: preview.status !== Image.Ready
                    anchors.centerIn: parent
                    spacing: 6
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; path: card.tab === "file" ? icons.screen : icons.drop; size: 22; color: theme.text2 }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: card.tab === "file" ? (card.mode !== "file" ? "Drop a picture or GIF here" : card.cooler.mode === "gif" ? "Playing your GIF" : "Showing your picture")
                            : card.screenOnly ? "Off" : "The cooler's own animation"
                        color: theme.text2; font.family: theme.body; font.pixelSize: 12
                    }
                }
                Text {
                    visible: drop.containsDrag
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 12; anchors.horizontalCenter: parent.horizontalCenter
                    text: "Drop to preview"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold
                }
                DropArea {
                    id: drop
                    anchors.fill: parent
                    enabled: card.hasScreen
                    keys: ["text/uri-list"]
                    onDropped: (d) => { if(d.urls.length > 0) card.chooseFile(d.urls[0].toString(), false) }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 12
                Overline { text: "SCREEN" }
                Segmented {
                    options: [ { text: card.screenOnly ? "Off" : "Built-in", value: "builtin" }, { text: "Live face", value: "face" }, { text: "Picture or GIF", value: "file" } ]
                    current: card.tab
                    onPicked: (v) => { if(card.pick) card.dropPick(); card.wantFace = ""; card.want = v }
                }

                /* Choosing a file is a button of its own */
                RowLayout {
                    visible: card.tab === "file" && !card.pick
                    Layout.fillWidth: true
                    spacing: 14
                    Btn { text: card.mode === "file" ? "Choose another" : "Choose a picture or GIF"; variant: card.mode === "file" ? "" : "primary"; onClicked: card.chooseFile(screens.browse(), false) }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Any size works: TrapShack makes it fit this screen."; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                }

                /* Faces: equal chips in even rows, like the effect tiles */
                GridLayout {
                    id: faces
                    visible: !card.pick && card.tab === "face"
                    /* Liquid and pump only where something reads them */
                    readonly property var list: screens.faces.filter(function(f) { return f.id !== "cooler" || screens.cooling })
                    Layout.fillWidth: true
                    columns: root.evenColumns(list.length, Math.max(1, Math.floor((parent.width + 8) / 136)))
                    columnSpacing: 8; rowSpacing: 8
                    Repeater {
                        model: faces.list
                        Rectangle {
                            readonly property bool on: card.face === modelData.id
                            /* The same preferred width for every chip, so the columns share the row equally */
                            Layout.fillWidth: true
                            Layout.preferredWidth: 128
                            implicitHeight: 32; radius: theme.rSmall
                            color: on ? theme.lift : (faceMouse.containsMouse ? theme.hover : "transparent")
                            border.color: on ? theme.accent : theme.line
                            Text { id: faceText; anchors.centerIn: parent; text: modelData.title; color: on ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                            Clickable { name: modelData.title; round: 17; id: faceMouse; anchors.fill: parent; onClicked: { card.want = "face"; card.wantFace = modelData.id } }
                        }
                    }
                }

                RowLayout {
                    visible: !card.pick && card.tab === "face"
                    spacing: 10
                    Segmented {
                        options: [ { text: "°C", value: false }, { text: "°F", value: true } ]
                        current: card.cooler.fahrenheit === true
                        onPicked: (v) => screens.setScreen(card.cooler.key, { fahrenheit: v })
                    }
                    Segmented {
                        visible: card.face === "clock" || card.face === "custom"
                        options: [ { text: "24 hour", value: false }, { text: "12 hour", value: true } ]
                        current: card.cooler.clock12 === true
                        onPicked: (v) => screens.setScreen(card.cooler.key, { clock12: v })
                    }
                }

                /* Nothing changes on the screen before this */
                RowLayout {
                    visible: card.waiting || screens.preparing >= 0
                    Layout.fillWidth: true
                    spacing: 10
                    Btn {
                        visible: card.waiting
                        text: card.tab === "builtin" && card.screenOnly ? "Switch the screen off" : "Show on screen"
                        variant: "primary"; enabled: card.screenUsable; opacity: enabled ? 1 : 0.45
                        onClicked: card.show()
                    }
                    Btn { visible: card.want !== ""; text: "Cancel"; variant: "ghost"; onClicked: card.settled() }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: screens.preparing >= 0 ? "Making your GIF fit the screen… " + screens.preparing + "%"
                            : !card.screenUsable ? "Only a preview so far. Switch on Control above to put it on the screen." : "Only a preview until you show it."
                        color: theme.text2; font.family: theme.body; font.pixelSize: 12
                    }
                }

                /* How the screen sits and how bright it is */
                GridLayout {
                    visible: card.hasScreen && !card.pick && card.tab !== "builtin"
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 14; rowSpacing: 10
                    Text { text: "Turn"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                    Segmented {
                        options: [ { text: "0°", value: 0 }, { text: "90°", value: 90 }, { text: "180°", value: 180 }, { text: "270°", value: 270 } ]
                        current: card.cooler.turn || 0
                        onPicked: (v) => screens.setScreen(card.cooler.key, { turn: v })
                    }
                    Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        AccentSlider {
                            id: light
                            Layout.fillWidth: true
                            Layout.maximumWidth: 260
                            from: 20
                            Accessible.name: "Screen brightness"
                            onMoved2: lightSend.restart()
                            /* Follows the cooler, except while it is being dragged */
                            Binding on value { when: !light.pressed && !lightSend.running; value: card.cooler.brightness || 100 }
                        }
                        Text { text: Math.round(light.value) + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                        Timer { id: lightSend; interval: 200; onTriggered: screens.setScreen(card.cooler.key, { brightness: Math.round(light.value) }) }
                    }
                }

                RowLayout {
                    visible: card.hasScreen && card.controlled && !card.pick
                    Layout.fillWidth: true
                    spacing: 14
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Turn the screen off with the PC"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "When you shut down or the PC sleeps. It comes back on with the PC."; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
                    }
                    Toggle { name: "Turn the screen off with the PC"; checked: card.cooler.off_with_pc === true; onToggled: (on) => screens.setScreen(card.cooler.key, { off_with_pc: on }) }
                }

                /* Another program keeps putting its own on it */
                Text {
                    visible: card.screenUsable && card.cooler.screen_taken === true
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: card.cooler.pause_armoury ? "Another program keeps taking this screen. Close other cooler or screen apps."
                                                    : "Another program keeps taking this screen, most likely Armoury Crate. Pause it with the switch above."
                    color: theme.warn; font.family: theme.body; font.pixelSize: 12
                }

                /* A picture or GIF waiting to be sent */
                ColumnLayout {
                    visible: card.pick !== null
                    Layout.fillWidth: true
                    spacing: 10
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideMiddle
                        text: card.pick ? card.pick.name : ""
                        color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: card.pick ? card.pick.detail + (card.pick.gif ? ", at a speed it can show" : "") + ". Drag it to move it, scroll to zoom." : ""
                        color: theme.text2; font.family: theme.body; font.pixelSize: 12
                    }
                    Segmented {
                        id: fit
                        options: [ { text: "Fill the screen", value: "cover" }, { text: "Show it all", value: "contain" }, { text: "Blurred sides", value: "blur" } ]
                        current: fitChoice
                        property string fitChoice: "cover"
                        onPicked: (v) => { fitChoice = v; zoom.value = 1; screens.setFit(card.cooler.key, v) }
                    }
                    RowLayout {
                        spacing: 12
                        Text { text: "Zoom"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                        AccentSlider {
                            id: zoom
                            Layout.preferredWidth: 240
                            from: 1; to: 4; value: 1; stepSize: 0
                            Accessible.name: "Zoom"
                            onMoved2: screens.setZoom(card.cooler.key, value)
                        }
                    }
                    RowLayout {
                        spacing: 10
                        Btn { text: card.pick && card.pick.behind ? "Use as background" : "Show on screen"; variant: "primary"; enabled: card.pick !== null && (card.screenUsable || card.pick.behind === true) && !(card.pick.gif && screens.preparing >= 0); opacity: enabled ? 1 : 0.45; onClicked: { if(!card.pick.behind) { card.want = "file"; card.wantFace = "" } card.sendPick() } }
                        Btn { text: "Choose another"; onClicked: card.chooseFile(screens.browse(), card.pick.behind) }
                        Btn { text: "Cancel"; variant: "ghost"; onClicked: card.dropPick() }
                    }
                }

                Text {
                    visible: !card.screenUsable && !card.waiting
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: card.screenOnly && card.controlled ? "The screen works once its own app lets go of it."
                        : card.screenOnly ? "Set it all up here first if you like. It goes on the screen once you switch on Control."
                        : card.hasScreen && !card.cooler.screen.available && card.armouryRunning ? "Armoury Crate is using this screen. Pause it with the switch above and TrapShack takes over by itself."
                        : card.hasScreen && !card.cooler.screen.available ? "This screen's picture connection isn't available on this PC, so only the pump and fan can be run for now."
                        : !card.ready ? "The screen works once the cooler answers."
                        : "Set it all up here first if you like. It goes on the screen once you switch on Control."
                    color: theme.muted; font.family: theme.body; font.pixelSize: 12
                }
            }
        }
    }
}
