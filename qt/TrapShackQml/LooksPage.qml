import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Page {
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
        columns: Math.max(2, Math.floor(width / 210))
        columnSpacing: 14; rowSpacing: 14
        Repeater {
            model: app.quickLooks
            Rectangle {
                id: tile
                Layout.fillWidth: true
                implicitHeight: 138
                radius: 18
                color: tm.containsMouse ? theme.cardHi : theme.card
                border.color: tm.containsMouse ? theme.lineHi : theme.line
                Behavior on color { ColorAnimation { duration: 130 } }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10
                    spacing: 8
                    Rectangle {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        radius: 12; color: "#000000"
                        EffectPreview {
                            anchors.fill: parent
                            effect: modelData.effect; color: modelData.color
                            brightness: modelData.brightness; speed: modelData.speed
                            radius: 12; animate: tm.containsMouse
                        }
                    }
                    RowLayout {
                        Layout.leftMargin: 4; Layout.rightMargin: 4
                        Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 13.5; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        Icon { visible: tm.containsMouse; path: "M9 6l6 6-6 6"; size: 14; stroke: 2; color: theme.text2 }
                    }
                }
                MouseArea { id: tm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyQuickLook(index) }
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
                    font.family: theme.body; font.pixelSize: 13.5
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
            Text { visible: page.saveError !== ""; text: page.saveError; color: "#F87171"; font.family: theme.body; font.pixelSize: 12.5 }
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
                        Text { visible: page.confirmDelete === modelData.name; text: "Delete this look?"; color: theme.text2; font.family: theme.body; font.pixelSize: 12.5 }
                        Btn { visible: page.confirmDelete === modelData.name; text: "Cancel"; variant: "ghost"; implicitHeight: 34; onClicked: page.confirmDelete = "" }
                        Btn { visible: page.confirmDelete === modelData.name; text: "Delete"; variant: "danger"; implicitHeight: 34; onClicked: { app.deleteProfile(modelData.name); page.confirmDelete = "" } }
                    }
                    Rectangle { visible: index > 0; anchors.top: parent.top; x: 14; width: parent.width - 28; height: 1; color: theme.line }
                }
            }
        }
    }

    Text {
        visible: app.profiles.length === 0
        text: "No saved looks yet. Set things up the way you like, then name and save it above."
        color: theme.text2; font.family: theme.body; font.pixelSize: 13
    }
}
