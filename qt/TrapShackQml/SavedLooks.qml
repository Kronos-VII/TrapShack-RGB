import QtQuick
import QtQuick.Layouts

/* Your profiles, inside a card that already says so: save how the PC is set
   now, apply, rename, delete */
Item {
    id: looks
    function holds(p) { return p.screens && p.fans ? "Lights, screens and fans" : p.screens ? "Lights and screens" : p.fans ? "Lights and fans" : "Lights" }
    implicitHeight: column.implicitHeight + px(36)

    ProfileSheets { id: sheets }
    ColumnLayout {
        id: column
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.rightMargin: -px(10); anchors.topMargin: px(18)
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.bottomMargin: px(8); Layout.rightMargin: px(5)
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Each keeps your lighting, and your screens and cooling if you like."; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
            Btn { text: "Save as a Profile"; icon: icons.save; onClicked: root.saveLights() }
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
                Layout.fillWidth: true
                implicitHeight: px(72)
                Rectangle { width: parent.width - px(10); height: 1; color: theme.line }
                RowLayout {
                    anchors.fill: parent
                    spacing: px(10)
                    Icon { path: icons.looks; size: px(23); color: entry.p.active ? theme.accent : theme.text2 }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.leftMargin: px(8)
                        spacing: 2
                        Text { Layout.fillWidth: true; text: entry.p.name; color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.Medium; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: looks.holds(entry.p); color: theme.text2; font.family: theme.body; font.pixelSize: px(16); elide: Text.ElideRight }
                    }
                    Chip { visible: entry.p.active; text: "Active"; accent: true }
                    Chip { visible: entry.p.startup; text: "At startup" }
                    Btn { visible: !entry.p.active; text: "Apply"; implicitHeight: px(41); onClicked: app.applyProfile(entry.p.name) }
                    Btn { icon: icons.edit; variant: "ghost"; implicitHeight: px(41); tip: "Rename"; onClicked: sheets.rename(entry.p.name) }
                    Btn { icon: icons.trash; variant: "ghost"; implicitHeight: px(41); tip: "Delete"; onClicked: sheets.remove(entry.p.name) }
                }
            }
        }
    }
}
