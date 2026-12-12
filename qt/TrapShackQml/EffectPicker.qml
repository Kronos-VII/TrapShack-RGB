import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import TrapShack 1.0

/* What's playing, as a button: it opens every effect and scene. Resting on
   one previews it (hovered), a click plays it */
Rectangle {
    id: picker
    objectName: "effectPicker"
    function toggle() { if(menu.visible) menu.close(); else menu.open() }
    property int hovered: -1                /* the effect under the mouse, -1: none */
    readonly property alias open: menu.visible
    readonly property var current: app.effects.find(function(e) { return e.id === app.effect }) || null

    implicitHeight: 64
    radius: 18
    color: button.containsMouse || menu.visible ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0.04)
    border.color: menu.visible ? theme.tint(0.5) : theme.line
    Behavior on color { ColorAnimation { duration: 120 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10; anchors.rightMargin: 18
        spacing: 14
        EffectLogo {
            Layout.preferredWidth: 44; Layout.preferredHeight: 44
            effect: app.isOn ? app.effect : 7
            color: app.color
            animate: root.inFront && app.isOn
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { Layout.fillWidth: true; text: picker.current && app.isOn ? picker.current.name : "Off"; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Text { Layout.fillWidth: true; text: picker.current && picker.current.scene ? "Scene" : "Effect"; color: theme.text2; font.family: theme.body; font.pixelSize: 12 }
        }
        Icon { path: icons.chevron; size: 18; stroke: 2; color: theme.text2; rotation: menu.visible ? 180 : 0; Behavior on rotation { NumberAnimation { duration: 160 } } }
    }
    Clickable { name: "Choose an effect or scene"; round: 18; id: button; anchors.fill: parent; onClicked: picker.toggle() }

    Popup {
        id: menu
        width: Math.max(picker.width, 500)
        /* Under the button, or as far up and left as it takes to stay in the window */
        onAboutToShow: {
            var at = picker.mapToItem(root, 0, 0)
            x = Math.max(14 - at.x, Math.min(0, root.width - width - 14 - at.x))
            y = Math.max(14 - at.y, Math.min(picker.height + 8, root.height - height - 14 - at.y))
        }
        padding: 16
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        onClosed: picker.hovered = -1
        background: Rectangle { radius: 22; color: "#17171B"; border.color: theme.lineHi }
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 130 }
            NumberAnimation { property: "scale"; from: 0.98; to: 1; duration: 160; easing.type: Easing.OutCubic }
        }
        exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: 90 } }

        contentItem: ColumnLayout {
            spacing: 12
            Repeater {
                model: [ { title: "EFFECTS IN YOUR COLOUR", scenes: false }, { title: "SCENES", scenes: true } ]
                ColumnLayout {
                    id: group
                    readonly property bool scenes: modelData.scenes
                    Layout.fillWidth: true
                    spacing: 6
                    Overline { text: modelData.title; Layout.leftMargin: 6; Layout.topMargin: group.scenes ? 4 : 0 }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 4; rowSpacing: 4
                        Repeater {
                            model: app.effects.filter(function(e) { return e.scene === group.scenes })
                            Rectangle {
                                readonly property bool on: app.isOn && app.effect === modelData.id
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                implicitHeight: 52
                                radius: 14
                                color: on ? theme.tint(0.13) : (choice.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
                                border.color: on ? theme.tint(0.4) : "transparent"
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8; anchors.rightMargin: 8
                                    spacing: 10
                                    EffectLogo {
                                        Layout.preferredWidth: 36; Layout.preferredHeight: 36
                                        effect: modelData.id
                                        color: app.color
                                        animate: menu.visible && (choice.containsMouse || parent.parent.on)
                                    }
                                    Text { Layout.fillWidth: true; text: modelData.name; color: parent.parent.on || choice.containsMouse ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                }
                                Clickable {
                                    id: choice
                                    name: modelData.name; round: 14
                                    anchors.fill: parent
                                    onContainsMouseChanged: if(containsMouse) picker.hovered = modelData.id; else if(picker.hovered === modelData.id) picker.hovered = -1
                                    onClicked: { app.applyEffect(modelData.id); menu.close() }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
