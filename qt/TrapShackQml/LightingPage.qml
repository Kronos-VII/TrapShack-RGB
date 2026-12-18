import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Everything about the light in one place: what plays on the left, how it
   looks (colour, speed, which devices) on the right */
ScrollPage {
    id: page
    objectName: "lightingPage"

    /* Colour effects show in your colour, even while a scene is playing */
    property color previewColor: app.usesColor ? app.color : theme.accent
    Connections { target: app; function onLookChanged() { if(app.usesColor) page.previewColor = app.color; hexField.follow() } }
    readonly property bool stacked: width < 1060
    /* The effect under the pointer plays on the preview */
    property int hovered: -1
    readonly property var hoveredEffect: {
        for(var i = 0; i < app.effects.length; i++) if(app.effects[i].id === hovered) return app.effects[i]
        return null
    }

    PageHeader {
        title: "Lighting"
        subtitle: root.lightingView === "looks" ? "One click sets every device. Save your own to come back to any time."
                : "Pick how every light moves. Effects use your colour, scenes bring their own."
        actions: [ Segmented {
            options: [{ text: "Effects", value: "effects" }, { text: "Looks", value: "looks" }]
            current: root.lightingView
            onPicked: (v) => root.lightingView = v
        } ]
    }

    /* What is playing, live on the PC */
    Rectangle {
        visible: root.lightingView === "effects"
        Layout.fillWidth: true
        implicitHeight: 160
        radius: theme.rHero
        color: theme.bg0
        border.color: theme.line
        clip: true
        PcScene {
            id: preview
            ground: theme.bg0
            x: 12; y: 1; height: parent.height - 2; width: height * 4 / 3
            effect: page.hovered >= 0 ? page.hovered : app.effect
            color: app.color
            brightness: page.hovered >= 0 ? 100 : (app.isOn ? Math.max(25, app.brightness) : 0)
            speed: page.hovered >= 0 ? 50 : app.speed
            animate: root.inFront
        }
        ColumnLayout {
            anchors.left: preview.right; anchors.leftMargin: 24
            anchors.right: parent.right; anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            Overline { text: page.hovered >= 0 ? "Preview" : "Playing" }
            Text {
                Layout.fillWidth: true
                text: page.hoveredEffect ? page.hoveredEffect.name : (app.isOn ? app.lookTitle : "Lights off")
                color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold; elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: page.hoveredEffect ? page.hoveredEffect.description : app.lookDetail
                color: theme.text2; font.family: theme.body; font.pixelSize: 13; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: page.stacked ? 1 : 2
        columnSpacing: 24; rowSpacing: 24

        /* What plays */
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 22

            Repeater {
                model: root.lightingView === "looks" ? [{ title: "Ready-made", list: app.quickLooks }]
                     : [{ title: "In your colour", list: app.effects.filter(function(e) { return !e.scene }) },
                        { title: "Scenes",         list: app.effects.filter(function(e) { return e.scene }) }]
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Overline { text: modelData.title }
                    /* As few rows as fit, with the tiles shared out evenly over them
                       (nine is 5 + 4, never 7 + 2), so every section lines up alike */
                    GridLayout {
                        id: tiles
                        readonly property int fit: Math.max(1, Math.floor((parent.width + 8) / 104))
                        readonly property int rows2: Math.ceil(modelData.list.length / fit)
                        Layout.fillWidth: true
                        columns: Math.max(1, Math.ceil(modelData.list.length / Math.max(1, rows2)))
                        columnSpacing: 8; rowSpacing: 8
                        Repeater {
                            model: modelData.list
                            EffectTile {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 104
                                Layout.preferredHeight: 96
                                readonly property bool look: modelData.effect !== undefined
                                effect: look ? modelData.effect : modelData.id
                                tint: look ? modelData.color : page.previewColor
                                title: modelData.name
                                detail: look ? "" : modelData.description
                                active: !look && app.isOn && app.effect === modelData.id
                                onClicked: look ? app.applyQuickLook(index) : app.applyEffect(modelData.id)
                                onHoveredChanged: if(!look) page.hovered = hovered ? modelData.id : (page.hovered === modelData.id ? -1 : page.hovered)
                            }
                        }
                    }
                }
            }

            SavedLooks { visible: root.lightingView === "looks"; Layout.fillWidth: true }
        }

        /* How it looks */
        Card {
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: page.stacked
            Layout.preferredWidth: page.stacked ? -1 : 360
            implicitHeight: side.implicitHeight + 48
            ColumnLayout {
                id: side
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 24
                spacing: 16

                RowLayout {
                    Layout.fillWidth: true
                    Overline { text: "COLOUR"; Layout.fillWidth: true }
                    TextField {
                        id: hexField
                        function follow() { if(!activeFocus) text = app.color.toString().toUpperCase() }
                        Component.onCompleted: follow()
                        implicitWidth: 96; implicitHeight: 32
                        color: theme.text
                        font.family: theme.mono; font.pixelSize: 13
                        font.capitalization: Font.AllUppercase
                        horizontalAlignment: Text.AlignHCenter
                        selectByMouse: true
                        maximumLength: 7
                        Accessible.name: "Colour code"
                        validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
                        background: Rectangle { radius: theme.rSmall; color: theme.bg0; border.color: hexField.activeFocus ? theme.accent : theme.line }
                        onEditingFinished: {
                            var t = text.replace("#", "")
                            if(t.length === 6) app.applyColor("#" + t)
                            else text = app.color.toString().toUpperCase()
                        }
                    }
                }
                ColorPickerBox {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    value: app.color
                    onPicked: (c) => app.pickColor(c)
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 5
                    Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; size: 24 } }
                }
                Flow {
                    visible: app.recentColors.length > 0
                    Layout.fillWidth: true
                    spacing: 5
                    Repeater { model: app.recentColors; ColorDot { swatch: modelData; size: 18 } }
                }

                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    enabled: app.isOn
                    opacity: enabled ? 1 : 0.4
                    Overline { text: "BRIGHTNESS"; Layout.preferredWidth: 76 }
                    AccentSlider { Layout.fillWidth: true; value: app.brightness; Accessible.name: "Brightness"; onMoved2: (v) => app.setBrightness(v) }
                    Text { text: app.brightness + "%"; color: theme.text; font.family: theme.mono; font.pixelSize: 13; Layout.preferredWidth: 40; horizontalAlignment: Text.AlignRight }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    enabled: app.usesSpeed
                    opacity: enabled ? 1 : 0.4
                    Overline { text: "SPEED"; Layout.preferredWidth: 76 }
                    AccentSlider { Layout.fillWidth: true; value: app.speed; Accessible.name: "Speed"; onMoved2: (v) => app.setSpeed(v) }
                    Text { text: app.usesSpeed ? app.speed + "%" : "--"; color: theme.text; font.family: theme.mono; font.pixelSize: 13; Layout.preferredWidth: 40; horizontalAlignment: Text.AlignRight }
                }

                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }

                RowLayout {
                    Layout.fillWidth: true
                    Overline { text: "PLAYS ON"; Layout.fillWidth: true }
                    Text {
                        readonly property int included: app.targets.filter(function(t) { return t.included }).length
                        text: included + " of " + app.targets.length
                        color: theme.text2; font.family: theme.mono; font.pixelSize: 12
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: app.targets
                        Rectangle {
                            implicitHeight: 32
                            implicitWidth: chipRow.implicitWidth + 20
                            radius: theme.rSmall
                            color: modelData.included ? theme.bg2 : "transparent"
                            border.color: modelData.included ? "transparent" : theme.line
                            opacity: modelData.included ? 1 : 0.6
                            RowLayout {
                                id: chipRow
                                anchors.centerIn: parent
                                spacing: 8
                                Icon { path: modelData.included ? icons.check : icons.device(modelData.kind); size: 14; stroke: 2; color: modelData.included ? theme.text : theme.text2 }
                                Text { Layout.maximumWidth: 230; elide: Text.ElideRight; text: modelData.name; color: modelData.included ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                            }
                            Clickable { name: modelData.name; round: theme.rSmall; anchors.fill: parent; onClicked: app.setTarget(modelData.key, !modelData.included) }
                        }
                    }
                }
            }
        }
    }
}
