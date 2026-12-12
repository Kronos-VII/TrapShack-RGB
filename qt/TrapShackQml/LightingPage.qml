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

    GridLayout {
        Layout.fillWidth: true
        columns: page.stacked ? 1 : 2
        columnSpacing: 22; rowSpacing: 22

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
                    Text { text: modelData.title; color: theme.text; font.family: theme.display; font.pixelSize: 18; font.weight: Font.DemiBold }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Math.max(1, Math.floor(width / 270))
                        columnSpacing: 12; rowSpacing: 12
                        Repeater {
                            model: modelData.list
                            EffectCard {
                                readonly property bool look: modelData.effect !== undefined
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                effect: look ? modelData.effect : modelData.id
                                tint: look ? modelData.color : page.previewColor
                                title: modelData.name
                                detail: look ? "" : modelData.description
                                active: !look && app.isOn && app.effect === modelData.id
                                onClicked: look ? app.applyQuickLook(index) : app.applyEffect(modelData.id)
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
            implicitHeight: side.implicitHeight + 44
            ColumnLayout {
                id: side
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 22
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
                        font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold
                        font.capitalization: Font.AllUppercase
                        horizontalAlignment: Text.AlignHCenter
                        selectByMouse: true
                        maximumLength: 7
                        Accessible.name: "Colour code"
                        validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
                        background: Rectangle { radius: 10; color: Qt.rgba(1, 1, 1, 0.05); border.color: hexField.activeFocus ? theme.tint(0.6) : theme.line }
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
                    enabled: app.usesSpeed
                    opacity: enabled ? 1 : 0.4
                    Overline { text: "SPEED" }
                    AccentSlider { Layout.fillWidth: true; value: app.speed; Accessible.name: "Speed"; onMoved2: (v) => app.setSpeed(v) }
                    Text { text: app.usesSpeed ? app.speed + "%" : "—"; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.features: { "tnum": 1 }; Layout.preferredWidth: 36; horizontalAlignment: Text.AlignRight }
                }

                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.line }

                RowLayout {
                    Layout.fillWidth: true
                    Overline { text: "PLAYS ON"; Layout.fillWidth: true }
                    Text {
                        readonly property int included: app.targets.filter(function(t) { return t.included }).length
                        text: included + " of " + app.targets.length
                        color: theme.text2; font.family: theme.body; font.pixelSize: 12
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: app.targets
                        Rectangle {
                            implicitHeight: 36
                            implicitWidth: chipRow.implicitWidth + 24
                            radius: 18
                            color: modelData.included ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
                            border.color: modelData.included ? theme.lineHi : theme.line
                            opacity: modelData.included ? 1 : 0.6
                            RowLayout {
                                id: chipRow
                                anchors.centerIn: parent
                                spacing: 8
                                Icon { path: modelData.included ? icons.check : icons.device(modelData.kind); size: 14; stroke: 2.2; color: modelData.included ? theme.accent : theme.text2 }
                                Text { Layout.maximumWidth: 230; elide: Text.ElideRight; text: modelData.name; color: modelData.included ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                            }
                            Clickable { name: modelData.name; round: 17; anchors.fill: parent; onClicked: app.setTarget(modelData.key, !modelData.included) }
                        }
                    }
                }
            }
        }
    }
}
