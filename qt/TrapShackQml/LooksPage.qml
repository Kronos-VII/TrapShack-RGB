import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

ScrollPage {
    id: page
    property string saveError: ""
    property string confirmDelete: ""
    property string renaming: ""         /* the look whose name is being edited */
    property string renameError: ""
    function rename(from, to) {
        page.renameError = app.renameProfile(from, to)
        if(page.renameError === "") page.renaming = ""
    }

    PageHeader {
        title: "Looks"
        subtitle: "One click sets every device. Save your own to come back to them any time."
    }

    /* Ready-made looks */
    Text { text: "Ready-made"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold }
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
        Text { text: "Your looks"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold; Layout.fillWidth: true }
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
            Text { visible: page.saveError !== ""; text: page.saveError; color: theme.bad; font.family: theme.body; font.pixelSize: 13 }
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
                        readonly property bool editing: page.renaming === modelData.name
                        readonly property bool busy: editing || page.confirmDelete === modelData.name
                        Text { visible: !parent.editing; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                        TextField {
                            id: renameField
                            visible: parent.editing
                            Layout.fillWidth: true
                            implicitHeight: 36
                            text: modelData.name
                            color: theme.text
                            font.family: theme.body; font.pixelSize: 14
                            leftPadding: 12
                            selectByMouse: true
                            Accessible.name: "New name for " + modelData.name
                            background: Rectangle { radius: 10; color: Qt.rgba(1, 1, 1, 0.045); border.color: renameField.activeFocus ? theme.tint(0.55) : theme.line }
                            onVisibleChanged: if(visible) { text = modelData.name; forceActiveFocus(); selectAll() }
                            onAccepted: page.rename(modelData.name, text)
                            Keys.onEscapePressed: page.renaming = ""
                        }
                        Text { visible: parent.editing && page.renameError !== ""; text: page.renameError; color: theme.bad; font.family: theme.body; font.pixelSize: 12; Layout.maximumWidth: 260; elide: Text.ElideRight }
                        Btn { visible: parent.editing; text: "Cancel"; variant: "ghost"; implicitHeight: 34; onClicked: page.renaming = "" }
                        Btn { visible: parent.editing; text: "Rename"; variant: "primary"; implicitHeight: 34; onClicked: page.rename(modelData.name, renameField.text) }
                        Chip { visible: modelData.active && !parent.busy; text: "On now"; accent: true }
                        Chip { visible: modelData.startup && !parent.busy; text: "At startup" }
                        Btn {
                            visible: !parent.busy
                            text: modelData.active ? "Applied" : "Apply"
                            variant: modelData.active ? "ghost" : "secondary"
                            implicitHeight: 34
                            onClicked: app.applyProfile(modelData.name)
                        }
                        Btn {
                            visible: !parent.busy
                            icon: icons.edit; variant: "ghost"; implicitHeight: 34
                            tip: "Rename"
                            onClicked: { page.confirmDelete = ""; page.renameError = ""; page.renaming = modelData.name }
                        }
                        Btn {
                            visible: !parent.busy
                            icon: icons.trash; variant: "ghost"; implicitHeight: 34
                            tip: "Delete"
                            onClicked: { page.renaming = ""; page.confirmDelete = modelData.name }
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
