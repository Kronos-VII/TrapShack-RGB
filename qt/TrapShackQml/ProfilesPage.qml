import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Everything as you like it, kept under names: the lights, the screens and
   the fans, one click away */
ScrollPage {
    id: page
    objectName: "profilesPage"
    readonly property bool gaming: app.settings.windows === true       /* only Windows says what runs */
    readonly property real banner: px(150)                                 /* the picture */
    readonly property real tall: banner + px(gaming ? 184 : 134)
    ProfileSheets { id: sheets }

    Card {
        Layout.fillWidth: true
        implicitHeight: Math.max(cards.y + cards.implicitHeight + px(18), page.room)
        PanelHead {
            id: head
            text: "Your Profiles"
        }
        GridLayout {
            id: cards
            x: px(18); y: head.height + px(14); width: parent.width - px(36)
            columns: page.width < px(1180) ? 2 : 3
            columnSpacing: px(16); rowSpacing: px(16)
            Repeater {
                model: app.profiles.length
                Card {
                    id: entry
                    readonly property var p: app.profiles[index] || ({ name: "", active: false, startup: false, screens: false, fans: false, fanPreset: "" })
                    readonly property bool lit: p.effect !== undefined
                    readonly property bool edited: p.active && app.profileEdited
                    readonly property var games: p.games || []
                    readonly property bool playing: games.some(function(g) { return g.on })
                    Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: page.tall
                    look: p.active ? SurfaceArt.PanelLit : SurfaceArt.Card
                    /* The PC as this profile lights it; it plays under the mouse */
                    HardwarePicture {
                        x: 1; y: 1; width: parent.width - 2; height: page.banner - 1
                        model: "pc"; badge: entry.lit ? entry.p.color : theme.muted
                        effect: entry.lit ? entry.p.effect : 0; color: entry.lit ? entry.p.color : "#000000"; second: entry.lit ? entry.p.second : "transparent"
                        speed: entry.lit ? entry.p.speed : 50; reverse: entry.lit && entry.p.reverse
                        level: entry.lit ? Math.max(20, entry.p.brightness) : 0
                        animate: hover.hovered && root.inFront && !app.reducedMotion
                    }
                    Rectangle {
                        x: 1; y: page.banner - height; width: parent.width - 2; height: page.banner * 0.62
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "transparent" }
                            GradientStop { position: 0.6; color: Qt.rgba(0.02, 0.02, 0.024, 0.82) }
                            GradientStop { position: 1.0; color: "#08080A" }
                        }
                    }
                    HoverHandler { id: hover }
                    Tip { visible: hover.hovered && called.truncated && hover.point.position.y < page.banner; text: entry.p.name; delay: 600 }
                    Column {
                        x: px(20); y: page.banner - height - px(4); width: parent.width - px(40)
                        spacing: px(2)
                        Text { id: called; width: parent.width; text: entry.p.name; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontHead; font.weight: Font.Bold; elide: Text.ElideRight }
                        Text { width: parent.width; text: (entry.lit ? entry.p.look : "Saved") + (entry.edited ? "  ·  Changed since you saved it" : entry.p.startup ? "  ·  Applied at startup" : ""); elide: Text.ElideRight; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                    }
                    /* What it brings back */
                    Row {
                        x: px(18); y: page.banner + px(12); width: parent.width - px(36)
                        spacing: px(8)
                        Repeater {
                            model: [ { text: "Lighting", icon: icons.colour, has: true }, { text: "Screens", icon: icons.screen, has: entry.p.screens }, { text: root.presetNames[entry.p.fanPreset] || "Cooling", icon: icons.preset(entry.p.fanPreset || "balanced"), has: entry.p.fans } ]
                            Item {
                                id: held
                                width: (parent.width - px(16)) / 3; height: px(48)
                                opacity: modelData.has ? 1 : 0.35
                                Surface { look: SurfaceArt.Field }
                                Row {
                                    anchors.centerIn: parent
                                    spacing: px(6)
                                    Icon { anchors.verticalCenter: parent.verticalCenter; path: modelData.icon; size: px(23); stroke: 1.5; color: theme.text }
                                    Text { width: Math.min(implicitWidth, held.width - px(38)); anchors.verticalCenter: parent.verticalCenter; text: modelData.text; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; fontSizeMode: Text.HorizontalFit; minimumPixelSize: px(12) }
                                }
                                HoverHandler { id: over }
                                Tip { visible: over.hovered; text: modelData.has ? (index === 2 ? "Cooling comes back with this profile" : "Comes back with this profile") : "Stays as it is when you apply this profile" }
                            }
                        }
                    }
                    /* The games it comes on with */
                    Item {
                        id: play
                        visible: page.gaming
                        x: px(18); y: page.banner + px(66); width: parent.width - px(36); height: px(44)
                        Rectangle { anchors.fill: parent; radius: theme.rSmall; color: pm.containsMouse ? theme.hover : "transparent" }
                        Icon { x: px(6); anchors.verticalCenter: parent.verticalCenter; path: icons.game; size: px(25); stroke: 1.5; color: entry.playing ? theme.bright : entry.games.length > 0 ? theme.text : theme.soft }
                        Text {
                            id: withGames
                            x: px(42); width: parent.width - x - px(30); anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight
                            text: entry.games.length === 0 ? "Turn on with a game" : (entry.playing ? "On for " : "Turns on with ") + (entry.playing ? entry.games.filter(function(g) { return g.on }) : entry.games).map(function(g) { return g.name }).join(", ")
                            color: entry.games.length > 0 || pm.containsMouse ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall
                        }
                        Icon { anchors.right: parent.right; anchors.rightMargin: px(4); anchors.verticalCenter: parent.verticalCenter; path: icons.right; size: px(18); stroke: 1.8; color: theme.soft }
                        Clickable { id: pm; name: "Games for " + entry.p.name; round: theme.rSmall; anchors.fill: parent; onClicked: sheets.games(entry.p.name) }
                        Tip { visible: pm.containsMouse && withGames.truncated; text: withGames.text; delay: 500 }
                    }
                    RowLayout {
                        x: px(18); y: page.tall - px(61); width: parent.width - px(36); height: px(43)
                        spacing: px(8)
                        Item {
                            visible: entry.p.active && !entry.edited
                            Layout.fillWidth: true; Layout.fillHeight: true
                            Accessible.role: Accessible.StaticText; Accessible.name: "Active"
                            Surface { look: SurfaceArt.Bright }
                            Row {
                                anchors.centerIn: parent
                                spacing: px(10)
                                Icon { anchors.verticalCenter: parent.verticalCenter; path: icons.check; size: px(20); stroke: 2.2; color: activeWord.color }
                                Text { id: activeWord; text: "Active"; color: rename.bright ? "#0A0A0E" : "#FFFFFF"; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                            }
                        }
                        Btn { visible: !entry.p.active || entry.edited; Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10; text: entry.edited ? "Put Back" : "Apply"; tip: entry.edited ? "Back to how you saved it" : ""; onClicked: app.applyProfile(entry.p.name) }
                        Btn { visible: entry.edited; variant: "primary"; Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 10; text: "Save"; tip: "Keeps your changes in this profile"; onClicked: root.saveLights() }
                        Small { id: rename; icon: icons.edit; tip: "Rename"; onClicked: sheets.rename(entry.p.name) }
                        Small { icon: icons.copy; tip: "Copy"; onClicked: app.copyProfile(entry.p.name) }
                        Small { icon: icons.trash; tip: "Delete"; onClicked: sheets.remove(entry.p.name) }
                    }
                }
            }
            Item {
                Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: page.tall
                Surface { look: SurfaceArt.Tile; hovered: nm.containsMouse }
                Column {
                    anchors.centerIn: parent; width: parent.width - px(50)
                    spacing: px(8)
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; path: icons.plusRound; size: px(44); stroke: 1.3; color: theme.text }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: "New Profile"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: Font.DemiBold }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: "Set your PC the way you like, then keep it here"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
                }
                Clickable { id: nm; name: "New profile"; round: theme.rTile; anchors.fill: parent; onClicked: root.saveLights() }
            }
            /* The last row keeps its shape */
            Repeater {
                model: (cards.columns - (app.profiles.length + 1) % cards.columns) % cards.columns
                Item { Layout.fillWidth: true; Layout.preferredWidth: px(13); implicitHeight: 1 }
            }
        }
    }
    component Small: Btn { implicitWidth: px(43); Layout.fillHeight: true }
}
