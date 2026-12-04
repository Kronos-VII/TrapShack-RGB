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
        columns: Math.max(2, Math.floor(width / 330))
        columnSpacing: 14; rowSpacing: 14

        Repeater {
            model: page.shown
            EffectCard {
                Layout.fillWidth: true
                effect: modelData.id
                tint: page.previewColor
                title: modelData.name
                detail: modelData.description
                active: app.effect === modelData.id
                onClicked: app.applyEffect(modelData.id)
            }
        }
    }
}
