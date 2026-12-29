import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/* The windows that rename and delete a profile, and pick its games */
Item {
    id: sheets
    property string name
    function rename(profile) { name = profile; problem.text = ""; newName.text = profile; renaming.open(); newName.forceActiveFocus(); newName.selectAll() }
    function remove(profile) { name = profile; deleting.open() }
    function games(profile) { name = profile; open = app.openPrograms(); playing.open() }
    readonly property var profile: app.profiles.find(function(p) { return p.name === sheets.name }) || ({ games: [] })
    property var open: []                   /* the programs that have a window now */
    /* The profile a program has, "" for none */
    function having(program) { var p = app.profiles.find(function(x) { return (x.games || []).some(function(g) { return g.program === program }) }); return p ? p.name : "" }
    parent: root
    anchors.fill: parent
    z: 100

    Sheet {
        id: renaming
        title: "Rename Profile"
        function finish() {
            problem.text = app.renameProfile(sheets.name, newName.text)
            if(problem.text === "") close()
        }
        Field { id: newName; Layout.fillWidth: true; Accessible.name: "Profile name"; onAccepted: renaming.finish() }
        Text { id: problem; visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: theme.bad; font.family: theme.body; font.pixelSize: theme.fontText }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: renaming.close() }
            Btn { text: "Rename"; variant: "primary"; onClicked: renaming.finish() }
        }
    }
    Sheet {
        id: playing
        objectName: "gamesSheet"
        title: "Games for " + sheets.name
        subtitle: "This profile turns on when one of these starts. When you close the game, everything goes back to how it was."
        panelWidth: px(680)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            ListView {
                Layout.fillWidth: true; implicitHeight: Math.min(count, 3) * px(62)
                clip: true; interactive: count > 3; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinBar {}
                model: sheets.profile.games || []
                delegate: Program { width: ListView.view.width - (ListView.view.interactive ? px(12) : 0); name: modelData.name; about: modelData.on ? "Running now, this profile is on" : modelData.program; icon: icons.trash; tip: "Remove"; onPressed: app.removeGame(modelData.program) }
            }
            Text { visible: (sheets.profile.games || []).length === 0; text: "None yet"; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: px(6)
            RowLayout {
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; text: "Open now"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                Btn { icon: icons.refresh; variant: "ghost"; tip: "Look again"; onClicked: sheets.open = app.openPrograms() }
            }
            ListView {
                id: running
                readonly property var others: sheets.open.filter(function(o) { return sheets.having(o.program) !== sheets.name })
                Layout.fillWidth: true; implicitHeight: Math.min(count, 3) * px(62)
                clip: true; interactive: count > 3; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinBar {}
                model: others.length
                delegate: Program {
                    readonly property var o: running.others[index] || ({ program: "", name: "", title: "" })
                    readonly property string has: sheets.having(o.program)
                    width: running.width - (running.interactive ? px(12) : 0)
                    name: o.title; about: o.program + (has !== "" ? "  ·  Turns on " + has + " now" : ""); icon: icons.plus; tip: "Add"
                    onPressed: app.addGame(sheets.name, o.program)
                }
            }
            Text { visible: running.count === 0; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Start the game and look again, or choose its file."; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontText }
        }
        RowLayout {
            /* Only a running app sees a game start */
            visible: app.settings.keepInTray !== true || app.settings.launchAtLogin !== true
            Layout.fillWidth: true
            spacing: px(14)
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "TrapShack sees a game start only while it runs."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
            Btn { text: "Keep It Running"; tip: "Opens with Windows and stays next to the clock when you close the window"; onClicked: { app.setSetting("keepInTray", true); app.setSetting("launchAtLogin", true) } }
        }
        RowLayout {
            Layout.fillWidth: true
            Btn { text: "Choose a File…"; icon: icons.folder; onClicked: app.browseGame(sheets.name) }
            Item { Layout.fillWidth: true }
            Btn { text: "Done"; variant: "primary"; onClicked: playing.close() }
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

    /* A game or app, and what can be done with it */
    component Program: Item {
        id: row
        property string name
        property string about
        property string icon
        property string tip
        signal pressed()
        Layout.fillWidth: true
        implicitHeight: px(62); height: implicitHeight
        Text { id: called; y: px(9); width: parent.width - px(60); text: row.name; elide: Text.ElideRight; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.Medium }
        Text { y: px(33); width: called.width; text: row.about; elide: Text.ElideRight; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        Btn { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; icon: row.icon; variant: "ghost"; tip: row.tip; onClicked: row.pressed() }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.line }
    }
}
