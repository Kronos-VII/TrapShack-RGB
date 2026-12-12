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
    signal chooseFile(string file)
    signal sendPick()
    signal dropPick()

    /* A newly chosen picture always starts out filling the screen */
    onPickChanged: fit.fitChoice = "cover"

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
    readonly property bool editing: screenUsable && !pick && mode === "face" && cooler.face === "custom"
    readonly property string faceSource: "image://screens/face/" + cooler.face + "/" + cooler.key + "/" + String(app.accent).substring(1)
                                         + "/" + app.cpuTemp + "/" + app.gpuTemp + "/" + app.cpuLoad + "/" + app.gpuLoad
                                         + "/" + tick + "/" + panelWidth + cooler.fahrenheit + cooler.clock12 + "/" + screens.revision

    /* Its pump as Fan Control runs it, and the preset the pump and block fan share */
    readonly property var own: app.fans.filter(function(f) { return f.id.indexOf(cooler.key + ":") === 0 })
    readonly property var pump: own.find(function(f) { return f.pump }) || null
    readonly property string coolerPreset: !pump ? "" : own.every(function(f) { return f.mode === "preset" && f.preset === pump.preset }) ? pump.preset : "own"

    implicitHeight: col.implicitHeight + 44

    function megabytes(n) { return (n / 1048576).toFixed(n < 1048576 ? 2 : 1) + " MB" }
    function number(v, unit) { return (v === undefined || v === null) ? "—" : Math.round(v).toLocaleString(Qt.locale(), "f", 0) + unit }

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
                width: 44; height: 44; radius: 14
                color: theme.tint(0.12); border.color: theme.tint(0.25)
                Icon { anchors.centerIn: parent; path: card.screenOnly ? icons.screen : icons.cooler; size: 22; color: Qt.lighter(theme.soft, 1.3) }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                RowLayout {
                    spacing: 10
                    Text { text: card.cooler.name; color: theme.text; font.family: theme.display; font.pixelSize: 19; font.weight: Font.Bold; elide: Text.ElideRight; Layout.maximumWidth: 420 }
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
                    { k: "Liquid",    v: card.r.coolant !== undefined && card.r.coolant !== null ? card.r.coolant.toFixed(1) + "°C" : "—", d: "" },
                    { k: "Pump",      v: card.number(card.r.pump_rpm, " RPM"), d: card.r.pump_percent !== undefined && card.r.pump_percent !== null ? card.r.pump_percent + "%" : "" },
                    { k: "Block fan", v: card.number(card.r.fan_rpm, " RPM"),  d: card.r.fan_percent !== undefined && card.r.fan_percent !== null ? card.r.fan_percent + "%" : "" }
                ]
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 70; radius: 16
                    color: Qt.rgba(1, 1, 1, 0.035); border.color: theme.line
                    ColumnLayout {
                        anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; anchors.leftMargin: 16
                        spacing: 2
                        Text { text: modelData.k; color: theme.muted; font.family: theme.body; font.pixelSize: 11 }
                        RowLayout {
                            spacing: 8
                            Text { text: modelData.v; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold; font.features: { "tnum": 1 } }
                            Text { visible: modelData.d !== ""; text: modelData.d; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.features: { "tnum": 1 } }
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
                color: "#050507"
                border.color: drop.containsDrag ? theme.accent : theme.lineHi
                border.width: drop.containsDrag ? 2 : 1

                Image {
                    id: preview
                    anchors.centerIn: parent
                    width: Math.round(card.panelWidth * card.previewScale); height: Math.round(card.panelHeight * card.previewScale)
                    cache: false
                    smooth: true
                    source: card.pick ? "image://screens/chosen/" + card.cooler.key + "/" + screens.revision
                          : card.mode === "face" ? card.faceSource
                          : card.mode === "file" && card.cooler.frame > 0 ? "image://screens/shown/" + card.cooler.key + "/" + screens.revision
                          : ""
                }
                /* A GIF about to be sent plays, as it will on the screen */
                AnimatedImage {
                    anchors.fill: preview
                    visible: card.pick !== null && card.pick.gif === true
                    playing: visible && root.inFront
                    source: visible ? card.pick.url : ""
                    clip: true
                    cache: false
                    fillMode: fit.fitChoice === "contain" ? Image.PreserveAspectFit : Image.PreserveAspectCrop
                    Rectangle { z: -1; anchors.fill: parent; color: "#000000" }
                }
                Column {
                    visible: preview.status !== Image.Ready
                    anchors.centerIn: parent
                    spacing: 6
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; path: card.mode === "file" ? icons.check : icons.drop; size: 22; color: theme.text2 }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: card.mode === "file" ? (card.cooler.mode === "gif" ? "Playing your GIF" : "Showing your picture")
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
                    enabled: card.screenUsable
                    keys: ["text/uri-list"]
                    onDropped: (d) => { if(d.urls.length > 0) card.chooseFile(d.urls[0].toString()) }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 12
                Overline { text: "SCREEN" }
                Segmented {
                    enabled: card.screenUsable
                    opacity: card.screenUsable ? 1 : 0.5
                    options: [ { text: card.screenOnly ? "Off" : "Built-in", value: "builtin" }, { text: "Live face", value: "face" }, { text: "Picture or GIF", value: "file" } ]
                    current: card.pick ? "file" : card.mode
                    onPicked: (v) => {
                        if(v === "builtin") screens.showBuiltIn(card.cooler.key)
                        else if(v === "face") screens.showFace(card.cooler.key, card.cooler.face || "temps", app.accent)
                        else card.chooseFile(screens.browse())
                    }
                }

                /* Faces */
                Flow {
                    visible: card.screenUsable && !card.pick && card.mode === "face"
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: screens.faces
                        Rectangle {
                            readonly property bool on: card.cooler.face === modelData.id
                            implicitHeight: 34; implicitWidth: faceText.implicitWidth + 28; radius: 17
                            color: on ? theme.tint(0.16) : (faceMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.04))
                            border.color: on ? theme.tint(0.5) : theme.line
                            Text { id: faceText; anchors.centerIn: parent; text: modelData.title; color: on ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                            Clickable { name: modelData.title; round: 17; id: faceMouse; anchors.fill: parent; onClicked: screens.showFace(card.cooler.key, modelData.id, app.accent) }
                        }
                    }
                }

                RowLayout {
                    visible: card.screenUsable && !card.pick && card.mode === "face"
                    spacing: 10
                    Segmented {
                        options: [ { text: "°C", value: false }, { text: "°F", value: true } ]
                        current: card.cooler.fahrenheit === true
                        onPicked: (v) => screens.setScreen(card.cooler.key, { fahrenheit: v })
                    }
                    Segmented {
                        visible: card.cooler.face === "clock"
                        options: [ { text: "24 hour", value: false }, { text: "12 hour", value: true } ]
                        current: card.cooler.clock12 === true
                        onPicked: (v) => screens.setScreen(card.cooler.key, { clock12: v })
                    }
                }

                /* How the screen sits and how bright it is */
                GridLayout {
                    visible: card.screenUsable && !card.pick && card.mode !== "builtin"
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
                        text: !card.pick ? "" : card.pick.gif ? "GIF, " + card.pick.frames + " frames. Plays from TrapShack, at the GIF's own speed."
                                                             : "Picture. The preview is exactly what the screen will show."
                        color: theme.text2; font.family: theme.body; font.pixelSize: 12
                    }
                    /* Size against what the service takes */
                    ColumnLayout {
                        visible: card.pick !== null && card.pick.gif === true
                        Layout.fillWidth: true
                        spacing: 5
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.08)
                            Rectangle {
                                height: parent.height; radius: 3
                                width: card.pick ? parent.width * Math.min(1, Math.max(0.02, card.pick.bytes / card.pick.limit)) : 0
                                color: card.pick && card.pick.bytes / card.pick.limit > 0.85 ? theme.warn : theme.accent
                            }
                        }
                        Text { text: card.pick ? card.megabytes(card.pick.bytes) + " of " + card.megabytes(card.pick.limit) : ""; color: theme.muted; font.family: theme.body; font.pixelSize: 11 }
                    }
                    Segmented {
                        id: fit
                        options: [ { text: "Fill the screen", value: "cover" }, { text: "Show it all", value: "contain" } ]
                        current: fitChoice
                        property string fitChoice: "cover"
                        onPicked: (v) => { fitChoice = v; screens.setFit(card.cooler.key, v) }
                    }
                    RowLayout {
                        spacing: 10
                        Btn { text: "Show on screen"; variant: "primary"; onClicked: card.sendPick() }
                        Btn { text: "Choose another"; onClicked: card.chooseFile(screens.browse()) }
                        Btn { text: "Cancel"; variant: "ghost"; onClicked: card.dropPick() }
                    }
                }

                Text {
                    visible: !card.screenUsable
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: card.screenOnly && card.controlled ? "The screen works once its own app lets go of it."
                        : card.screenOnly ? "Switch on control to choose what it shows. Pictures and GIFs can be dropped on the preview."
                        : card.hasScreen && !card.cooler.screen.available && card.armouryRunning ? "Armoury Crate is using this screen. Pause it with the switch above and TrapShack takes over by itself."
                        : card.hasScreen && !card.cooler.screen.available ? "This screen's picture connection isn't available on this PC, so only the pump and fan can be run for now."
                        : !card.ready ? "The screen works once the cooler answers."
                        : "Switch on control to choose what the screen shows. Pictures and GIFs can be dropped on the preview."
                    color: theme.muted; font.family: theme.body; font.pixelSize: 12
                }
            }
        }
    }
}
