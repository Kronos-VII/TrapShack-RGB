import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* The looks you saved: save what's playing, apply, rename, delete */
ColumnLayout {
    id: looks
    property string saveError: ""
    property string confirmDelete: ""
    property string renaming: ""         /* the look whose name is being edited */
    property string renameError: ""
    function rename(from, to) {
        looks.renameError = app.renameProfile(from, to)
        if(looks.renameError === "") looks.renaming = ""
    }
    spacing: 14

    /* Your looks */
    RowLayout {
        Layout.fillWidth: true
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
                        looks.saveError = app.saveProfile(nameField.text)
                        if(looks.saveError === "") nameField.text = ""
                    }
                }
            }
            Text { visible: looks.saveError !== ""; text: looks.saveError; color: theme.bad; font.family: theme.body; font.pixelSize: 13 }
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
                        readonly property bool editing: looks.renaming === modelData.name
                        readonly property bool busy: editing || looks.confirmDelete === modelData.name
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
                            onAccepted: looks.rename(modelData.name, text)
                            Keys.onEscapePressed: looks.renaming = ""
                        }
                        Text { visible: parent.editing && looks.renameError !== ""; text: looks.renameError; color: theme.bad; font.family: theme.body; font.pixelSize: 12; Layout.maximumWidth: 260; elide: Text.ElideRight }
                        Btn { visible: parent.editing; text: "Cancel"; variant: "ghost"; implicitHeight: 34; onClicked: looks.renaming = "" }
                        Btn { visible: parent.editing; text: "Rename"; variant: "primary"; implicitHeight: 34; onClicked: looks.rename(modelData.name, renameField.text) }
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
                            onClicked: { looks.confirmDelete = ""; looks.renameError = ""; looks.renaming = modelData.name }
                        }
                        Btn {
                            visible: !parent.busy
                            icon: icons.trash; variant: "ghost"; implicitHeight: 34
                            tip: "Delete"
                            onClicked: { looks.renaming = ""; looks.confirmDelete = modelData.name }
                        }
                        Text { visible: looks.confirmDelete === modelData.name; text: "Delete this look?"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                        Btn { visible: looks.confirmDelete === modelData.name; text: "Cancel"; variant: "ghost"; implicitHeight: 34; onClicked: looks.confirmDelete = "" }
                        Btn { visible: looks.confirmDelete === modelData.name; text: "Delete"; variant: "danger"; implicitHeight: 34; onClicked: { app.deleteProfile(modelData.name); looks.confirmDelete = "" } }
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
