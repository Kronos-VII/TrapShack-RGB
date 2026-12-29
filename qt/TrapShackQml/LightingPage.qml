import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* RGB Lighting: which devices follow, a PC lit the same way, the effects,
   the color, and how it plays. Pointing at an effect
   plays it on the picture only; clicking it lights the PC */
ScrollPage {
    id: page
    objectName: "lightingPage"
    spacing: px(16)

    property int hovered: -1            /* the effect under the mouse */
    property var hoveredLook: null      /* and the ready-made look it is part of */
    /* Colour effects show in your colour, even while a scene is playing */
    property color previewColor: app.usesColor ? app.color : theme.accent
    Connections { target: app; function onLookChanged() { if(app.usesColor) page.previewColor = app.color } }

    readonly property var playing: ({ effect: app.effect, color: app.color, second: app.second, speed: app.speed })
    readonly property var preview: hovered < 0 ? playing : hoveredLook ? hoveredLook : { effect: hovered, color: previewColor, second: app.second, speed: app.speed }

    readonly property bool narrow: width < px(1180)
    /* What a window taller than the design leaves over; the effects get the most of it */
    readonly property real spare: narrow ? 0 : Math.max(0, room - px(307) - px(264) - spacing - 1)

    readonly property bool all: app.targets.every(function(t) { return t.included })
    readonly property bool none: app.targets.length > 0 && !app.targets.some(function(t) { return t.included })
    function followAll() {
        for(var i = 0; i < app.targets.length; i++) if(!app.targets[i].included) app.setTarget(app.targets[i].key, true)
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: px(16)

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 570
            implicitHeight: px(307) + page.spare * 0.35
            PanelHead {
                text: "Device Selection"; icon: icons.layers
                Text { visible: text !== ""; text: root.scanShown ? "Looking for devices…" : page.none ? "No device ticked" : ""; color: page.none ? theme.warn : theme.text; font.family: theme.body; font.pixelSize: theme.fontText }
                Choice { visible: app.targets.length > 1; implicitWidth: px(126); implicitHeight: px(36); text: "All Devices"; tip: page.all ? "Every device follows. Click one below to leave it out" : "Let every device follow"; on: page.all; onClicked: page.followAll() }
            }
            ListView {
                id: devices
                anchors.fill: parent; anchors.topMargin: px(54); anchors.bottomMargin: px(12)
                topMargin: px(6); bottomMargin: px(6)
                clip: true
                spacing: px(7)
                /* Only whole rows show */
                readonly property real inside: height - topMargin - bottomMargin + spacing
                readonly property int  fit: Math.max(1, Math.min(count, Math.floor(inside / (px(52) + spacing))))
                readonly property real rowHeight: Math.min(px(72), inside / fit - spacing)
                boundsBehavior: Flickable.StopAtBounds
                model: app.targets.length
                ScrollBar.vertical: ThinBar { }
                delegate: Item {
                    id: row
                    readonly property var target: app.targets[index] || ({ key: "", name: "", included: false })
                    readonly property var device: app.devices[index] || ({ kind: "", name: "", type: "", leds: 0 })
                    width: devices.width; height: devices.rowHeight
                    Card {
                        anchors.fill: parent; anchors.leftMargin: px(21); anchors.rightMargin: px(18)
                        look: row.target.included ? SurfaceArt.RowOn : SurfaceArt.Tile
                        hovered: pick.containsMouse || open.containsMouse
                        CheckMark { x: px(20); anchors.verticalCenter: parent.verticalCenter; on: row.target.included }
                        HardwarePicture {
                            x: px(54); y: px(5); width: px(page.narrow ? 104 : 116); height: parent.height - px(10)
                            model: root.pictureOf(row.device)
                            screen: model === "cooler" && root.aios.length > 0 ? root.aios[0] : null
                            readonly property var light: row.target.included ? page.preview : page.playing
                            effect: light.effect; color: light.color; second: light.second; speed: light.speed
                        }
                        Column {
                            x: px(page.narrow ? 170 : 182); anchors.verticalCenter: parent.verticalCenter; width: parent.width - x - px(48)
                            Text { id: called; width: parent.width; text: row.target.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium; elide: Text.ElideRight }
                            Text { width: parent.width; text: row.device.leds + (row.device.leds === 1 ? " LED" : " LEDs"); color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; elide: Text.ElideRight }
                        }
                        Clickable { id: pick; name: (row.target.included ? "Leave out " : "Light ") + row.target.name; round: theme.rTile; anchors.fill: parent; onClicked: app.setTarget(row.target.key, !row.target.included) }
                        Tip { visible: pick.containsMouse && called.truncated; text: row.target.name; delay: 600 }
                        Clickable {
                            id: open
                            name: "Zones and colors of " + row.target.name
                            anchors.right: parent.right; width: px(48); height: parent.height; round: theme.rTile
                            onClicked: app.openDevice(index)
                            Icon { anchors.centerIn: parent; path: icons.right; size: px(24); stroke: 2; color: open.containsMouse ? "#FFFFFF" : theme.soft }
                            Tip { visible: open.containsMouse; text: "Its zones and colors"; delay: 400 }
                        }
                    }
                }
            }
            NothingFound { visible: app.targets.length === 0; text: root.scanShown ? "Looking for devices…" : "No lit devices found yet." }
        }

        /* Nobody's own PC: a place to see the light in */
        Item {
            Layout.fillWidth: true; Layout.preferredWidth: 768; Layout.fillHeight: true
            HardwarePicture {
                anchors.fill: parent
                model: "pc"
                effect: page.preview.effect; color: page.preview.color; second: page.preview.second; speed: page.preview.speed
            }
            Card { anchors.fill: parent; look: SurfaceArt.Frame }
            Rectangle {
                visible: page.hovered >= 0 && (page.hoveredLook !== null || page.hovered !== app.effect)
                x: px(16); y: px(14); width: only.implicitWidth + px(23); height: px(31); radius: theme.rSmall
                color: theme.bg2; border.color: theme.lineHi
                Text { id: only; anchors.centerIn: parent; text: "Preview"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall }
            }
            Btn { visible: app.canUndoLook; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: px(14); implicitHeight: px(38); icon: icons.undo; text: "Undo"; tip: "Back to the lighting before the last change"; onClicked: app.undoLook() }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.narrow ? 2 : 3
        columnSpacing: px(16); rowSpacing: px(16)

        /* The effects, or the ready-made looks */
        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 510
            implicitHeight: px(264) + page.spare * 0.65
            PanelHead {
                text: "Lighting Mode"; icon: icons.beat
                Segmented { small: true; options: [{ text: "Effects", value: false }, { text: "Looks", value: true }]; current: modes.ready; onPicked: (v) => { modes.ready = v; modes.positionViewAtBeginning(); if(!v) modes.showPlaying() } }
            }
            GridView {
                id: modes
                property bool ready: false          /* the looks, not the effects */
                readonly property var entries: ready ? app.quickLooks : app.effects
                readonly property int wide: Math.max(3, Math.floor(width / px(90)))
                anchors.fill: parent; anchors.leftMargin: px(16); anchors.rightMargin: px(12); anchors.topMargin: px(54); anchors.bottomMargin: px(8)
                topMargin: px(2)
                cellWidth: width / wide
                cellHeight: (height - topMargin) / Math.max(2, Math.floor((height - topMargin) / px(84)))
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                /* Beside the tiles, not on them */
                ScrollBar.vertical: ThinBar { parent: modes.parent; anchors.right: parent.right; anchors.rightMargin: px(4); anchors.top: modes.top; anchors.bottom: modes.bottom }
                model: entries.length
                /* The one playing is in sight when the page opens and when it changes elsewhere; never while you pick */
                function showPlaying() { if(ready) return; var at = app.effects.findIndex(function(e) { return e.id === app.effect }); if(at >= 0 && page.hovered < 0) positionViewAtIndex(at, GridView.Contain) }
                onVisibleChanged: if(visible) Qt.callLater(showPlaying)
                Component.onCompleted: Qt.callLater(showPlaying)
                Connections { target: app; function onLookChanged() { modes.showPlaying() } }
                delegate: Item {
                    id: cell
                    readonly property bool look: modes.ready
                    readonly property var entry: modes.entries[index] || ({ id: 0, index: 0, effect: 0, uses_color: false, second: "transparent", name: "", description: "", color: "#FFFFFF" })
                    width: modes.cellWidth; height: modes.cellHeight
                    EffectTile {
                        anchors.fill: parent; anchors.margins: px(5)
                        effect: cell.look ? cell.entry.effect : cell.entry.id
                        title: cell.entry.name
                        detail: cell.look ? (starred ? "Comes first on Overview" : "Star it to have it first on Overview") : cell.entry.description
                        color: cell.look ? cell.entry.color : page.previewColor; second: cell.look ? cell.entry.second : active && app.takesSecond ? app.second : "transparent"
                        active: cell.look ? root.plays(cell.entry) : app.isOn && app.effect === effect
                        canStar: true; starred: cell.entry.starred === true
                        onClicked: if(cell.look) app.applyQuickLook(cell.entry.index); else app.applyEffect(effect)
                        onStarClicked: if(cell.look) app.starLook(cell.entry.index, !starred); else app.starEffect(effect, !starred)
                        /* A new favorite moves up and another effect lands under the mouse */
                        onEffectChanged: if(hovered) page.hovered = effect
                        onHoveredChanged: {
                            var mine = cell.look ? cell.entry : null
                            if(hovered) { page.hoveredLook = mine; page.hovered = effect }
                            else if(page.hovered === effect && page.hoveredLook === mine) { page.hovered = -1; page.hoveredLook = null }
                        }
                    }
                }
            }
        }

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 440
            implicitHeight: px(264) + page.spare * 0.65
            id: colors
            /* With the height for it the wheel is as large as fits, the ways to an exact color
               and the last ones used under it; else those sit beside the wheel */
            readonly property bool tall: height >= px(350)
            /* The wheel and all round it are for one of the two */
            property bool forSecond: false
            readonly property bool two: app.takesSecond && app.second.a > 0
            readonly property color now: forSecond ? app.second : app.color
            onTwoChanged: if(!two) forSecond = false
            function use(c) { if(forSecond) app.setSecond(c, true); else app.applyColor(c) }
            PanelHead {
                text: "Color"; icon: icons.colour
                Btn { visible: app.takesSecond && !colors.two; implicitHeight: px(36); icon: icons.plusRound; text: "Second Color"; tip: "The effect runs between two colors instead of going dark"; onClicked: { app.setTwoColors(true); colors.forSecond = true } }
                OneOfTwo { visible: colors.two; name: "First color"; shade: app.color; on: !colors.forSecond; onClicked: colors.forSecond = false }
                Btn { visible: colors.two; variant: "ghost"; implicitWidth: px(34); implicitHeight: px(34); icon: icons.swap; iconSize: px(20); tip: "Swap the two"; onClicked: app.swapColors() }
                OneOfTwo { visible: colors.two; name: "Second color"; shade: app.second; on: colors.forSecond; onClicked: colors.forSecond = true }
                Btn { visible: colors.two; variant: "ghost"; implicitWidth: px(34); implicitHeight: px(34); icon: icons.close; iconSize: px(18); tip: "Back to one color"; onClicked: app.setTwoColors(false) }
            }
            ColorPickerBox {
                id: wheel
                readonly property real high: height + (colors.tall ? px(56) : 0)
                x: px(22); y: px(51) + (parent.height - px(51) - high) / 2 - px(1)
                width: Math.min(parent.width - px(colors.tall ? 187 : 226), parent.height - px(colors.tall ? 126 : 62)); height: width
                value: colors.now
                onPicked: (c) => { if(colors.forSecond) app.setSecond(c, false); else app.pickColor(c) }
            }
            Column {
                id: swatches
                readonly property real start: wheel.x + wheel.width
                x: start + (parent.width - start - width) / 2
                y: wheel.y + (wheel.height - height - (colors.tall ? 0 : exact.height + px(13))) / 2
                spacing: px(6)
                Text { text: "Presets"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontText }
                Grid {
                    columns: colors.tall ? 3 : 4; spacing: px(6)
                    Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; current: Qt.colorEqual(colors.now, swatch) && app.usesColor; onPicked: (c) => colors.use(c) } }
                }
            }
            Row {
                id: exact
                x: colors.tall ? wheel.x : swatches.x
                y: colors.tall ? wheel.y + wheel.height + px(18) : swatches.y + swatches.height + px(13)
                height: px(38); spacing: px(9)
                Dropper { onPicked: (c) => colors.use(c) }
                HexField { id: hex; width: px(92); height: px(38); leftPadding: px(9); rightPadding: px(6); font.pixelSize: theme.fontText; value: colors.now; onPicked: (c) => colors.use(c) }
                Row {
                    visible: colors.tall
                    anchors.verticalCenter: parent.verticalCenter
                    leftPadding: px(6); spacing: px(6)
                    Text { visible: app.recentColors.length > 0; anchors.verticalCenter: parent.verticalCenter; rightPadding: px(3); text: "Recent"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                    Repeater { model: colors.tall ? app.recentColors.slice(0, 4) : []; ColorDot { width: px(33); swatch: modelData; current: Qt.colorEqual(colors.now, swatch) && app.usesColor; onPicked: (c) => colors.use(c) } }
                }
                Item {
                    visible: !colors.tall
                    width: px(30); height: px(38)
                    Rectangle { anchors.centerIn: parent; width: px(28); height: width; radius: px(6); color: colors.now; border.color: Qt.rgba(1, 1, 1, 0.22) }
                    Clickable { id: recent; name: "Recent colors"; round: theme.rSmall; anchors.fill: parent; onClicked: recents.opened ? recents.close() : recents.open() }
                    Tip { visible: recent.containsMouse && !recents.opened; text: "Recent colors"; delay: 400 }
                    Popup {
                        id: recents
                        x: parent.width - width; y: -height - px(8)
                        padding: px(14)
                        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                        background: Rectangle { radius: theme.r; color: theme.bg2; border.color: theme.lineHi }
                        contentItem: Column {
                            spacing: px(9)
                            Text { text: app.recentColors.length > 0 ? "Recent colors" : "Colors you use show up here."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                            Row { spacing: px(6); Repeater { model: app.recentColors; ColorDot { swatch: modelData; current: Qt.colorEqual(colors.now, swatch) && app.usesColor; onPicked: (c) => { colors.use(c); recents.close() } } } }
                        }
                    }
                }
            }
        }

        Card {
            Layout.fillWidth: true; Layout.preferredWidth: 390
            Layout.columnSpan: page.narrow ? 2 : 1
            implicitHeight: px(264) + page.spare * 0.65
            PanelHead {
                text: "Lighting Control"; icon: icons.sliders
                Btn { icon: icons.settings; iconSize: px(24); variant: "ghost"; implicitWidth: px(36); implicitHeight: px(36); tip: "Advanced lighting"; onClicked: more.open() }
                Toggle { name: "Lights"; checked: app.isOn; onToggled: app.power()
                    HoverHandler { id: overLights }
                    Tip { visible: overLights.hovered; text: app.isOn ? "Turn every light off. Your look is kept." : "Turn the lights back on"; delay: 400 } }
            }
            ColumnLayout {
                anchors.fill: parent; anchors.leftMargin: px(28); anchors.rightMargin: px(22); anchors.topMargin: px(60); anchors.bottomMargin: px(18)
                spacing: 0; uniformCellSizes: true
                Level { icon: icons.sun; title: "Brightness"; value: app.brightness; enabled: app.isOn; onMoved: (v) => app.setBrightness(v) }
                Level { icon: icons.clock; title: "Speed"; value: app.speed; enabled: app.usesSpeed; onMoved: (v) => app.setSpeed(v) }
                RowLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    spacing: px(22)
                    Icon { path: icons.refresh; size: px(32); stroke: 1.5; color: theme.text }
                    Text { Layout.fillWidth: true; text: "Keep in Step"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge
                        Tip { visible: overStep.hovered; width: px(400); text: "Moving effects play in time with each other on every device, whatever the brand. Uses a little CPU while one plays. Lian Li wireless devices keep their own timing." } }
                    Toggle { name: "Keep in Step"; checked: app.settings.syncEffects === true; onToggled: (on) => app.setSetting("syncEffects", on) }
                    HoverHandler { id: overStep }
                }
                RowLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    spacing: px(22)
                    Icon { path: icons.swap; size: px(32); stroke: 1.5; color: theme.text; opacity: app.usesDirection ? 1 : 0.4 }
                    Unused { visible: !app.usesDirection; Layout.fillWidth: true; title: "Direction" }
                    Text { visible: app.usesDirection; Layout.fillWidth: true; text: "Direction"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
                    Repeater {
                        model: [ { icon: icons.arrowBack, reverse: true, name: "Backwards" }, { icon: icons.arrow, reverse: false, name: "Forwards" } ]
                        Choice {
                            visible: app.usesDirection
                            Layout.preferredWidth: px(76); implicitHeight: px(38)
                            name: modelData.name; icon: modelData.icon; tip: modelData.name
                            on: app.reverse === modelData.reverse
                            onClicked: app.setReverse(modelData.reverse)
                        }
                    }
                }
            }
        }
    }

    Sheet {
        id: more
        parent: root
        objectName: "lightingMore"
        title: "Advanced Lighting"
        panelWidth: px(720)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            SettingRow { title: "Show Every Effect on Every Device"; text: "When a device doesn't have an effect built in, TrapShack draws it so everything matches. Off uses the closest built-in one, which costs nothing."
                Toggle { checked: app.settings.fillIn === true; onToggled: (on) => app.setSetting("fillIn", on) } }
            SettingRow { divider: false; title: "Smart Lights & Network Devices"; text: "Philips Hue, Nanoleaf, WLED, E1.31 and more."
                Btn { text: "Set Up"; onClicked: { more.close(); app.openAdvanced("network") } } }
        }
    }

    /* One of the two colors of an effect; the wheel is for the one with the white line */
    component OneOfTwo: Item {
        id: one
        property string name
        property color shade
        property bool on
        signal clicked()
        implicitWidth: px(42); implicitHeight: px(34)
        Rectangle {
            anchors.fill: parent; anchors.margins: px(2); radius: px(6)
            color: one.shade
            border.color: one.on ? "#FFFFFF" : Qt.rgba(1, 1, 1, pickOne.containsMouse ? 0.6 : 0.22); border.width: one.on ? Math.max(1, px(2)) : 1
        }
        Clickable { id: pickOne; name: one.name; round: theme.rSmall; anchors.fill: parent; onClicked: one.clicked() }
        Tip { visible: pickOne.containsMouse; text: one.name; delay: 400 }
    }

    /* What the effect playing has no use for says so, instead of only looking dim */
    component Unused: RowLayout {
        property string title
        Text { Layout.fillWidth: true; text: parent.title; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontLarge }
        Text { text: app.isOn ? "Not used" : "Lights off"; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontSmall }
    }
    /* A named slider with its icon and its value */
    component Level: RowLayout {
        id: level
        property string icon
        property string title
        property int value
        signal moved(int value)
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: px(22)
        Icon { path: level.icon; size: px(32); stroke: 1.5; color: theme.text; opacity: level.enabled ? 1 : 0.4 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Unused { visible: !level.enabled; Layout.fillWidth: true; title: level.title }
            RowLayout {
                visible: level.enabled
                Text { Layout.fillWidth: true; text: level.title; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
                Text { text: level.value + " %"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.features: { "tnum": 1 } }
            }
            AccentSlider { Layout.fillWidth: true; value: level.value; Accessible.name: level.title; onMoved2: (v) => level.moved(v) }
        }
    }
}
