import QtQuick
import QtQuick.Layouts

/* Your profiles: save how the PC is set now, apply, rename, delete */
Item {
    id: looks
    property bool plain: false           /* inside a card that already says what it is */
    property string confirmDelete: ""
    property string renaming: ""         /* the profile whose name is being edited */
    property string renameError: ""
    function rename(from, to) {
        renameError = app.renameProfile(from, to)
        if(renameError === "") renaming = ""
    }
    function holds(p) { return p.screens && p.fans ? "Lights, screens and fans" : p.screens ? "Lights and screens" : p.fans ? "Lights and fans" : "Lights" }
    implicitHeight: column.implicitHeight + px(36)

    Card { visible: !looks.plain; anchors.fill: parent }
    ColumnLayout {
        id: column
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.leftMargin: looks.plain ? 0 : px(26); anchors.rightMargin: looks.plain ? -px(10) : px(15); anchors.topMargin: px(18)
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.bottomMargin: px(8); Layout.rightMargin: px(5)
            Heading { Layout.fillWidth: true; text: looks.plain ? "" : "Your profiles" }
            Btn { text: "Save as a profile"; icon: icons.save; onClicked: root.saveLights() }
        }
        Text {
            visible: app.profiles.length === 0
            Layout.fillWidth: true; Layout.bottomMargin: px(10)
            wrapMode: Text.WordWrap
            text: "None yet. Set your PC the way you like and save it: it's one click away from then on."
            color: theme.text2; font.family: theme.body; font.pixelSize: px(17)
        }
        Repeater {
            model: app.profiles.length
            Item {
                id: entry
                readonly property var p: app.profiles[index] || ({ name: "", active: false, startup: false })
                readonly property bool editing: p.name !== "" && looks.renaming === p.name
                readonly property bool deleting: p.name !== "" && looks.confirmDelete === p.name
                readonly property bool busy: editing || deleting
                Layout.fillWidth: true
                implicitHeight: px(72)
                Rectangle { width: parent.width - px(10); height: 1; color: theme.line }
                RowLayout {
                    anchors.fill: parent
                    spacing: px(10)
                    Icon { path: icons.looks; size: px(23); color: entry.p.active ? theme.accent : theme.text2 }
                    ColumnLayout {
                        visible: !entry.editing
                        Layout.fillWidth: true; Layout.leftMargin: px(8)
                        spacing: 2
                        Text { Layout.fillWidth: true; text: entry.p.name; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.Medium; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: looks.holds(entry.p); color: theme.text2; font.family: theme.body; font.pixelSize: px(16); elide: Text.ElideRight }
                    }
                    Field {
                        id: newName
                        visible: entry.editing
                        Layout.fillWidth: true
                        Accessible.name: "New name for " + entry.p.name
                        onVisibleChanged: if(visible) { text = entry.p.name; forceActiveFocus(); selectAll() }
                        onAccepted: looks.rename(entry.p.name, text)
                        Keys.onEscapePressed: looks.renaming = ""
                    }
                    Text { visible: entry.editing && looks.renameError !== ""; Layout.maximumWidth: px(333); text: looks.renameError; color: theme.bad; font.family: theme.body; font.pixelSize: px(17); elide: Text.ElideRight }
                    Btn { visible: entry.editing; text: "Cancel"; variant: "ghost"; implicitHeight: px(41); onClicked: looks.renaming = "" }
                    Btn { visible: entry.editing; text: "Rename"; variant: "primary"; implicitHeight: px(41); onClicked: looks.rename(entry.p.name, newName.text) }
                    Chip { visible: entry.p.active && !entry.busy; text: "On now"; accent: true }
                    Chip { visible: entry.p.startup && !entry.busy; text: "At startup" }
                    Btn { visible: !entry.busy && !entry.p.active; text: "Apply"; implicitHeight: px(41); onClicked: app.applyProfile(entry.p.name) }
                    Btn { visible: !entry.busy; icon: icons.edit; variant: "ghost"; implicitHeight: px(41); tip: "Rename"; onClicked: { looks.confirmDelete = ""; looks.renameError = ""; looks.renaming = entry.p.name } }
                    Btn { visible: !entry.busy; icon: icons.trash; variant: "ghost"; implicitHeight: px(41); tip: "Delete"; onClicked: { looks.renaming = ""; looks.confirmDelete = entry.p.name } }
                    Text { visible: entry.deleting; text: "Delete this profile?"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
                    Btn { visible: entry.deleting; text: "Cancel"; variant: "ghost"; implicitHeight: px(41); onClicked: looks.confirmDelete = "" }
                    Btn { visible: entry.deleting; text: "Delete"; variant: "danger"; implicitHeight: px(41); onClicked: { app.deleteProfile(entry.p.name); looks.confirmDelete = "" } }
                }
            }
        }
    }
}
