import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* RGB Lighting: the hardware as it is lit at the top, what plays below it,
   and how it looks on the right. Pointing at an effect plays it on the
   picture only; clicking it lights the PC */
ScrollPage {
    id: page
    objectName: "lightingPage"

    /* Colour effects show in your colour, even while a scene is playing */
    property color previewColor: app.usesColor ? app.color : theme.accent
    Connections { target: app; function onLookChanged() { if(app.usesColor) page.previewColor = app.color } }
    property int hovered: -1
    readonly property bool narrow: width < 820
    readonly property real tall: room - body.y

    /* The pictures to flip through: one of each kind that is connected */
    readonly property var pictures: {
        var out = [], seen = {}
        for(var i = 0; i < app.devices.length; i++) {
            var p = root.pictureOf(app.devices[i])
            if(seen[p]) continue
            seen[p] = true
            if(p === "fans") out.unshift(p); else out.push(p)
        }
        return out.length > 0 ? out : ["fans"]
    }
    property int at: 0
    readonly property string picture: pictures[Math.min(at, pictures.length - 1)]
    function flip(by) { at = (Math.min(at, pictures.length - 1) + by + pictures.length) % pictures.length }

    Card {
        Layout.fillWidth: true
        implicitHeight: 226
        Item {
            anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: quick.left
            HardwarePicture {
                anchors.fill: parent; anchors.margins: 10; anchors.leftMargin: 56; anchors.rightMargin: 56
                model: page.picture
                screen: page.picture === "cooler" && root.aios.length > 0 ? root.aios[0] : null
                effect: page.hovered >= 0 ? page.hovered : app.effect
                color: page.hovered >= 0 ? page.previewColor : app.color
            }
            /* Which part this is, and that pointing at an effect only plays it here */
            Row {
                visible: page.pictures.length > 1
                anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 10
                spacing: 6
                Repeater { model: page.pictures.length; Rectangle { width: index === Math.min(page.at, page.pictures.length - 1) ? 16 : 6; height: 4; radius: 2; color: width > 6 ? theme.accent : theme.thumb; Behavior on width { NumberAnimation { duration: theme.move } } } }
            }
            Rectangle {
                visible: page.hovered >= 0 && page.hovered !== app.effect
                x: 14; y: 12; width: only.implicitWidth + 18; height: 24; radius: theme.rSmall
                color: theme.bg2; border.color: theme.lineHi
                Text { id: only; anchors.centerIn: parent; text: "Preview"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
            }
            Arrow { visible: page.pictures.length > 1; x: 12; anchors.verticalCenter: parent.verticalCenter; icon: icons.left; tip: "Previous"; onClicked: page.flip(-1) }
            Arrow { visible: page.pictures.length > 1; anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; icon: icons.right; tip: "Next"; onClicked: page.flip(1) }
        }
        Rectangle { anchors.right: quick.left; y: 1; width: 1; height: parent.height - 2; color: theme.line }
        ColumnLayout {
            id: quick
            anchors.right: parent.right; anchors.rightMargin: 24; anchors.verticalCenter: parent.verticalCenter
            width: page.narrow ? 290 : 340
            spacing: 14
            RowLayout {
                Layout.fillWidth: true; Layout.leftMargin: 24
                Name { text: "Device" }
                Dropdown {
                    Layout.fillWidth: true
                    Accessible.name: "Device"
                    model: [{ text: "All Devices", value: -1 }].concat(app.devices.map(function(d) { return { text: d.title, value: d.index } }))
                    currentIndex: 0
                    /* One on its own has its own page: effect, colours and zones */
                    onActivated: (i) => { if(i > 0) app.openDevice(model[i].value); currentIndex = 0 }
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.leftMargin: 24
                Name { text: "Sync Mode" }
                Text { Layout.fillWidth: true; text: "Sync All Devices"; color: theme.soft; font.family: theme.body; font.pixelSize: 13 }
                Toggle { name: "Sync all devices"; checked: app.settings.syncEffects === true; onToggled: (on) => app.setSetting("syncEffects", on) }
            }
            ColumnLayout {
                Layout.fillWidth: true; Layout.leftMargin: 24
                spacing: 2
                enabled: app.isOn; opacity: enabled ? 1 : 0.4
                Name { text: "Brightness" }
                RowLayout {
                    spacing: 12
                    AccentSlider { Layout.fillWidth: true; value: app.brightness; Accessible.name: "Brightness"; onMoved2: (v) => app.setBrightness(v) }
                    Percent { value: app.brightness }
                }
            }
        }
    }

    GridLayout {
        id: body
        Layout.fillWidth: true
        columns: page.narrow ? 1 : 2
        columnSpacing: theme.gap; rowSpacing: theme.gap

        ColumnLayout {
            id: left
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 10; Layout.minimumWidth: 0
            spacing: theme.gap

            Segmented {
                options: [ { text: "Effects", value: "effects" }, { text: "Color", value: "colour" }, { text: "Zones", value: "zones" }, { text: "Advanced", value: "advanced" } ]
                current: root.lightingView
                onPicked: (v) => root.lightingView = v
            }

            /* Effects, then the ready-made looks and your profiles */
            Flickable {
                id: shelf
                visible: root.lightingView === "effects"
                Layout.fillWidth: true
                /* Room round the tiles for the light of the chosen one */
                Layout.margins: -8
                implicitHeight: (page.narrow ? inside.implicitHeight : page.tall - 52) + 16
                contentHeight: inside.implicitHeight + 16
                interactive: contentHeight > height + 1
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: shelf.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    contentItem: Rectangle { implicitWidth: 4; radius: 2; color: theme.thumb }
                }
                ColumnLayout {
                    id: inside
                    x: 8; y: 8; width: shelf.width - 16
                    spacing: 14
                    GridLayout {
                        id: tiles
                        /* Whole rows fill the space; the rest are a scroll away */
                        readonly property int lines: Math.max(1, Math.round((page.tall - 44) / 118))
                        readonly property real tileHeight: page.narrow ? 112 : (page.tall - 52 - (lines - 1) * 8) / lines
                        Layout.fillWidth: true
                        columns: Math.max(1, Math.floor((left.width + 8) / 128))
                        columnSpacing: 8; rowSpacing: 8
                        Repeater {
                            model: app.effects.length
                            EffectTile {
                                readonly property var entry: app.effects[index] || ({ id: 0, name: "", description: "", starred: false })
                                Layout.fillWidth: true; Layout.preferredWidth: 100
                                Layout.preferredHeight: tiles.tileHeight
                                effect: entry.id
                                tint: active ? page.previewColor : "#E9EAEF"
                                title: entry.name
                                detail: entry.description
                                active: app.isOn && app.effect === entry.id
                                canStar: true; starred: entry.starred
                                onClicked: app.applyEffect(entry.id)
                                onStarClicked: app.starEffect(entry.id, !starred)
                                /* A new favorite moves up and another effect lands under the mouse */
                                onEffectChanged: if(hovered) page.hovered = effect
                                onHoveredChanged: page.hovered = hovered ? entry.id : (page.hovered === entry.id ? -1 : page.hovered)
                            }
                        }
                    }
                    Heading { text: "Ready-made looks"; Layout.topMargin: 6 }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: tiles.columns
                        columnSpacing: 8; rowSpacing: 8
                        Repeater {
                            model: app.quickLooks.length
                            EffectTile {
                                readonly property var entry: app.quickLooks[index] || ({ name: "", effect: 0, color: "#000000" })
                                Layout.fillWidth: true; Layout.preferredWidth: 100
                                Layout.preferredHeight: tiles.tileHeight
                                effect: entry.effect; tint: entry.color; title: entry.name
                                onClicked: app.applyQuickLook(index)
                            }
                        }
                    }
                    SavedLooks { Layout.fillWidth: true }
                }
            }

            /* Any colour at all */
            Card {
                visible: root.lightingView === "colour"
                Layout.fillWidth: true
                implicitHeight: Math.max(360, page.tall - 52)
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 20
                    spacing: 14
                    ColorPickerBox { Layout.fillWidth: true; Layout.fillHeight: true; value: app.color; onPicked: (c) => app.pickColor(c) }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; size: 22; onPicked: (c) => app.applyColor(c) } }
                    }
                    RowLayout {
                        visible: app.recentColors.length > 0
                        spacing: 8
                        Name { text: "Recent"; Layout.preferredWidth: 60 }
                        Repeater { model: app.recentColors; ColorDot { swatch: modelData; size: 22; onPicked: (c) => app.applyColor(c) } }
                    }
                }
            }

            /* Which devices follow, and the way to each one's zones */
            Card {
                visible: root.lightingView === "zones"
                Layout.fillWidth: true
                implicitHeight: Math.max(zones.implicitHeight + 24, page.tall - 52)
                ColumnLayout {
                    id: zones
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 20; anchors.topMargin: 8
                    spacing: 0
                    Repeater {
                        model: app.targets.length
                        SettingRow {
                            readonly property var target: app.targets[index] || ({ key: "", name: "", included: false })
                            title: target.name
                            text: target.included ? "Plays what you pick here" : "Left as it is"
                            divider: index < app.targets.length - 1
                            Btn { text: "Zones"; variant: "ghost"; implicitHeight: 32; onClicked: app.openDevice(index) }
                            Toggle { checked: target.included; onToggled: (on) => app.setTarget(target.key, on) }
                        }
                    }
                    Text { visible: app.targets.length === 0; Layout.topMargin: 16; text: "No lit devices found yet."; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                }
            }

            Card {
                visible: root.lightingView === "advanced"
                Layout.fillWidth: true
                implicitHeight: Math.max(more.implicitHeight + 24, page.tall - 52)
                ColumnLayout {
                    id: more
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                    anchors.margins: 20; anchors.topMargin: 8
                    spacing: 0
                    SettingRow { title: "Lights"; text: "Everything on or off at once. Your look is kept."
                        Toggle { name: "Lights"; checked: app.isOn; onToggled: app.power() } }
                    LightingSettings { }
                    SettingRow { title: "Match the app to my lighting"; text: "The app takes on the color of your lights, and drifts through a scene's colors while one plays."
                        Toggle { checked: app.settings.followLighting === true; onToggled: (on) => app.setSetting("followLighting", on) } }
                    SettingRow { divider: false; title: "Smart lights and network devices"; text: "Philips Hue, Nanoleaf, WLED, E1.31 and more."
                        Btn { text: "Set up"; onClicked: app.openAdvanced("network") } }
                }
            }
        }

        /* How it looks */
        Card {
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: page.narrow
            Layout.preferredWidth: page.narrow ? -1 : 284
            implicitHeight: page.narrow ? side.implicitHeight + 40 : Math.max(side.implicitHeight + 40, page.tall)
            ColumnLayout {
                id: side
                anchors.fill: parent; anchors.margins: 20
                spacing: 0
                Heading { text: "Effect Settings" }
                Rectangle { Layout.fillWidth: true; Layout.topMargin: 12; implicitHeight: 1; color: theme.line }

                Name { text: "Color"; Layout.topMargin: 12 }
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 8
                    spacing: 10
                    Item {
                        implicitWidth: 36; implicitHeight: 36
                        Surface { look: SurfaceArt.Button }
                        Rectangle { anchors.fill: parent; anchors.margins: 5; radius: 3; color: app.color }
                    }
                    HexField { Layout.fillWidth: true; value: app.color; onPicked: (c) => app.applyColor(c) }
                    Item {
                        implicitWidth: 44; implicitHeight: 44
                        EffectSwatch { anchors.fill: parent; effect: 4; inner: 0.0; inset: 0.0 }
                        Clickable { id: wheel; name: "Any color"; round: 22; anchors.fill: parent; onClicked: root.lightingView = "colour" }
                        Tip { visible: wheel.containsMouse; text: "Any color"; delay: 400 }
                    }
                }
                Name { text: "Speed"; Layout.topMargin: 18; opacity: app.usesSpeed ? 1 : 0.4 }
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 2
                    spacing: 12
                    enabled: app.usesSpeed; opacity: enabled ? 1 : 0.4
                    AccentSlider { Layout.fillWidth: true; value: app.speed; Accessible.name: "Speed"; onMoved2: (v) => app.setSpeed(v) }
                    Percent { value: app.speed }
                }

                Name { text: "Direction"; Layout.topMargin: 16; opacity: app.usesDirection ? 1 : 0.4 }
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 8
                    spacing: 8
                    enabled: app.usesDirection
                    Repeater {
                        model: [ { icon: icons.arrowBack, reverse: true, name: "Backwards" }, { icon: icons.arrow, reverse: false, name: "Forwards" } ]
                        Choice {
                            Layout.fillWidth: true; Layout.preferredWidth: 10
                            name: modelData.name; icon: modelData.icon
                            on: app.usesDirection && app.reverse === modelData.reverse
                            onClicked: app.setReverse(modelData.reverse)
                        }
                    }
                }

                Item { Layout.fillHeight: true; Layout.minimumHeight: 14 }
                Btn { Layout.fillWidth: true; implicitHeight: 40; variant: "primary"; text: "Apply"; tip: "Sends this look to your devices again"; onClicked: app.applyEffect(app.effect) }
            }
        }
    }

    component Name: Text { color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; Layout.preferredWidth: 80 }
    component Percent: Text {
        property int value
        text: value + " %"; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.features: { "tnum": 1 }
        horizontalAlignment: Text.AlignRight; Layout.preferredWidth: 44
    }
}
