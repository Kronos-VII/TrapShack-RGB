import QtQuick
import QtQuick.Layouts

/* The windows that rename and delete a profile */
Item {
    id: sheets
    property string name
    function rename(profile) { name = profile; problem.text = ""; newName.text = profile; renaming.open(); newName.forceActiveFocus(); newName.selectAll() }
    function remove(profile) { name = profile; deleting.open() }
    parent: root
    anchors.fill: parent
    z: 100

    Sheet {
        id: renaming
        title: "Rename profile"
        function finish() {
            problem.text = app.renameProfile(sheets.name, newName.text)
            if(problem.text === "") close()
        }
        Field { id: newName; Layout.fillWidth: true; Accessible.name: "Profile name"; onAccepted: renaming.finish(); Keys.onEscapePressed: renaming.close() }
        Text { id: problem; visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: theme.bad; font.family: theme.body; font.pixelSize: px(17) }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: renaming.close() }
            Btn { text: "Rename"; variant: "primary"; onClicked: renaming.finish() }
        }
    }
    Sheet {
        id: deleting
        title: "Delete this profile?"
        subtitle: sheets.name + " goes for good. Your PC stays as it is now."
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: deleting.close() }
            Btn { text: "Delete"; variant: "danger"; onClicked: { app.deleteProfile(sheets.name); deleting.close() } }
        }
    }
}
