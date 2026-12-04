import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

ScrollPage {
    id: page
    property string saveError: ""
    property string confirmDelete: ""

    PageHeader {
        title: "Looks"
        subtitle: "One click sets every device. Save your own to come back to them any time."
    }

    /* Ready-made looks */
    Text { text: "Ready-made"; color: theme.text; font.family: theme.display; font.pixelSize: 18; font.weight: Font.DemiBold }
    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(2, Math.floor(width / 300))
        columnSpacing: 14; rowSpacing: 14
        Repeater {
            model: app.quickLooks
            EffectCard {
                Layout.fillWidth: true
                implicitHeight: 96
                effect: modelData.effect
                tint: modelData.color
                brightness: modelData.brightness
                speed: modelData.speed
                title: modelData.name
                onClicked: app.applyQuickLook(index)
            }
        }
    }

    /* Your looks */
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        Text { text: "Your looks"; color: theme.text; font.family: theme.display; font.pixelSize: 18; font.weight: Font.DemiBold; Layout.fillWidth: true }
    }

    Card {
        Layout.fillWidth: true
        implicitHeight: saveCol.implicitHeight + 36
        ColumnLayout {
            id: saveCol
            anchors.fill: parent; anchors.margins: 18
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                TextField {
                    id: nameField
                    Layout.fillWidth: true
                    implicitHeight: 40
                    placeholderText: "Name the current look, e.g. Night mode"
                    placeholderTextColor: theme.muted
                    color: theme.text
                    font.family: theme.body; font.pixelSize: 14
                    leftPadding: 14
                    selectByMouse: true
                    background: Rectangle {
                        radius: 11
                        color: Qt.rgba(1, 1, 1, 0.045)
                        border.color: nameField.activeFocus ? theme.tint(0.55) : theme.line
                    }
                    onAccepted: saveBtn.clicked()
                }
                Btn {
                    id: saveBtn
                    text: "Save look"; icon: icons.save; variant: "primary"
                    onClicked: {
                        page.saveError = app.saveProfile(nameField.text)
                        if(page.saveError === "") nameField.text = ""
                    }
                }
            }
            Text { visible: page.saveError !== ""; text: page.saveError; color: "#F87171"; font.family: theme.body; font.pixelSize: 13 }
        }
    }

    Card {
        Layout.fillWidth: true
        implicitHeight: listCol.implicitHeight + 16
        visible: app.profiles.length > 0
        ColumnLayout {
            id: listCol
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
            anchors.margins: 8
            spacing: 0
            Repeater {
                model: app.profiles
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 62
                    radius: 14
                    color: rm.containsMouse ? Qt.rgba(1, 1, 1, 0.035) : "transparent"
                    MouseArea { id: rm; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14; anchors.rightMargin: 10
                        spacing: 12
                        Rectangle {
                            width: 36; height: 36; radius: 11
                            color: modelData.active ? theme.tint(0.14) : Qt.rgba(1, 1, 1, 0.05)
                            border.color: modelData.active ? theme.tint(0.3) : theme.line
                            Icon { anchors.centerIn: parent; path: icons.looks; size: 17; color: modelData.active ? theme.accent : theme.text2 }
                        }
                        Text { text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                        Chip { visible: modelData.active; text: "On now"; accent: true }
                        Chip { visible: modelData.startup; text: "At startup" }
                        Btn {
                            visible: page.confirmDelete !== modelData.name
                            text: modelData.active ? "Applied" : "Apply"
                            variant: modelData.active ? "ghost" : "secondary"
                            implicitHeight: 34
                            onClicked: app.applyProfile(modelData.name)
                        }
                        Btn {
                            visible: page.confirmDelete !== modelData.name
                            icon: icons.trash; variant: "ghost"; implicitHeight: 34
                            onClicked: page.confirmDelete = modelData.name
                        }
                        Text { visible: page.confirmDelete === modelData.name; text: "Delete this look?"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                        Btn { visible: page.confirmDelete === modelData.name; text: "Cancel"; variant: "ghost"; implicitHeight: 34; onClicked: page.confirmDelete = "" }
                        Btn { visible: page.confirmDelete === modelData.name; text: "Delete"; variant: "danger"; implicitHeight: 34; onClicked: { app.deleteProfile(modelData.name); page.confirmDelete = "" } }
                    }
                    Rectangle { visible: index > 0; anchors.top: parent.top; x: 14; width: parent.width - 28; height: 1; color: theme.line }
                }
            }
        }
    }

    EmptyState {
        visible: app.profiles.length === 0
        icon: icons.looks
        title: "No saved looks yet"
        text: "Set your lights the way you like, give it a name above and save it. It'll be one click away from here."
    }
}
