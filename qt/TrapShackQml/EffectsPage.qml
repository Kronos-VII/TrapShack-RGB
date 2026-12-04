import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

ScrollPage {
    id: page
    property bool scenes: false
    /* Colour effects preview in your colour, even while a scene is playing */
    property color previewColor: app.usesColor ? app.color : theme.accent
    Connections { target: app; function onLookChanged() { if(app.usesColor) page.previewColor = app.color } }
    readonly property var shown: app.effects.filter(function(e) { return e.scene === page.scenes })

    PageHeader {
        title: "Effects"
        subtitle: "Pick how every light moves. Colour effects use your colour; scenes bring their own."
        actions: [ Segmented {
            options: [{ text: "Colour effects", value: false }, { text: "Scenes", value: true }]
            current: page.scenes
            onPicked: (v) => page.scenes = v
        } ]
    }

    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(2, Math.floor(width / 250))
        columnSpacing: 16; rowSpacing: 16

        Repeater {
            model: page.shown
            Rectangle {
                id: tile
                readonly property bool active: app.effect === modelData.id
                Layout.fillWidth: true
                implicitHeight: 196
                radius: 18
                color: tileMouse.containsMouse ? theme.cardHi : theme.card
                border.color: active ? theme.tint(0.75) : (tileMouse.containsMouse ? theme.lineHi : theme.line)
                border.width: active ? 1.5 : 1
                Behavior on border.color { ColorAnimation { duration: 140 } }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10
                    EffectPreview {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        effect: modelData.id
                        color: page.previewColor
                        brightness: 100
                        speed: 50
                        radius: 12
                        /* Only the hovered and active tiles move: keeps the page light */
                        animate: tile.active || tileMouse.containsMouse
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Rectangle {
                            visible: tile.active
                            implicitWidth: liveText.implicitWidth + 16; implicitHeight: 22; radius: 11
                            color: theme.tint(0.2)
                            Text { id: liveText; anchors.centerIn: parent; text: "ACTIVE"; color: theme.accent; font.family: theme.body; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                        }
                    }
                    Text { Layout.fillWidth: true; text: modelData.description; color: theme.text2; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
                }
                MouseArea { id: tileMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyEffect(modelData.id) }
            }
        }
    }
}
