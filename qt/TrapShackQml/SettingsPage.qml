import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Settings: sections on the left, one at a time on the right */
Item {
    id: page
    readonly property var s: app.settings
    property string section: app.uiSetting("settings_section", "appearance") || "appearance"
    function show(id) { section = id; app.setUiSetting("settings_section", id); if(id === "apps") app.refreshConflicts() }

    readonly property var sections: [
        { id: "appearance", name: "Appearance",           hint: "Accent colour and drawing",          icon: icons.colour },
        { id: "startup",    name: "Startup & background", hint: "Restore at startup, sign-in, tray",  icon: icons.power },
        { id: "lighting",   name: "Lighting",             hint: "Sync and effects on every device",   icon: icons.effects },
        { id: "fans",       name: "Cooling",               hint: "Fan control and matched speeds",     icon: icons.fan },
        { id: "coolers",    name: "Coolers & screens",    hint: "Cooler control and Armoury Crate",   icon: icons.screen },
        { id: "apps",       name: "Other RGB apps",       hint: "Apps that can fight over your lights", icon: icons.alert },
        { id: "devices",    name: "Devices & advanced",   hint: "Rescan, network devices, logs",      icon: icons.devices },
        { id: "about",      name: "About & updates",      hint: "Version and automatic updates",      icon: icons.home }
    ].filter(function(s) { return s.id !== "coolers" || screens.any })

    Connections { target: app; function onSettingsSectionRequested(id) { page.show(id) } }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.y + body.implicitHeight + root.pageFoot
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            bottomPadding: root.pageFoot
            policy: flick.contentHeight > flick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.18) }
        }

        ColumnLayout {
            id: body
            /* Narrower margins in small windows, as on every other page */
            readonly property real margin: flick.width < 1000 ? 24 : 40
            width: Math.min(flick.width - margin * 2, root.pageMax)
            x: (flick.width - width) / 2; y: 16
            spacing: 24

            PageHeader { title: "Settings"; subtitle: "Make TrapShack RGB yours. Everything here is saved straight away." }

            RowLayout {
                Layout.fillWidth: true
                spacing: 28

                /* Section list */
                ColumnLayout {
                    Layout.preferredWidth: flick.width < 1100 ? 220 : 260
                    Layout.fillWidth: false
                    Layout.alignment: Qt.AlignTop
                    spacing: 4
                    Repeater {
                        model: page.sections
                        Rectangle {
                            readonly property bool sel: page.section === modelData.id
                            Layout.fillWidth: true
                            implicitHeight: flick.width >= 1100 ? 62 : 44
                            radius: theme.r
                            color: sel ? theme.lift : (sm.containsMouse ? theme.hover : "transparent")
                            Behavior on color { ColorAnimation { duration: 100 } }
                            Rectangle { visible: parent.sel; x: 0; anchors.verticalCenter: parent.verticalCenter; width: 2; height: 22; color: theme.accent }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16; anchors.rightMargin: 12
                                spacing: 12
                                Icon { path: modelData.icon; size: 18; color: parent.parent.sel ? theme.text : theme.text2 }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text { Layout.fillWidth: true; text: modelData.name; color: parent.parent.parent.sel || sm.containsMouse ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
                                    /* Narrow windows keep the menu to its names rather than cutting the hints short */
                                    Text { visible: flick.width >= 1100; Layout.fillWidth: true; text: modelData.hint; color: theme.muted; font.family: theme.body; font.pixelSize: 12; elide: Text.ElideRight }
                                }
                            }
                            Clickable { name: modelData.name; round: theme.r; id: sm; anchors.fill: parent; onClicked: page.show(modelData.id) }
                        }
                    }
                }

                /* The section */
                Card {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: sec.implicitHeight + 40
                    ColumnLayout {
                        id: sec
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                        anchors.leftMargin: 26; anchors.rightMargin: 26; anchors.topMargin: 22
                        spacing: 0

                        Text {
                            Layout.bottomMargin: 6
                            text: { for(var i = 0; i < page.sections.length; i++) if(page.sections[i].id === page.section) return page.sections[i].name; return "" }
                            color: theme.text; font.family: theme.body; font.pixelSize: 16; font.weight: Font.DemiBold
                        }

                        /* Appearance */
                        ColumnLayout {
                            visible: page.section === "appearance"
                            Layout.fillWidth: true
                            spacing: 0
                            SettingRow {
                                title: "Accent colour"
                                text: "Colours the whole app. Black and red is the TrapShack default."
                                divider: false
                            }
                            Flow {
                                Layout.fillWidth: true
                                Layout.bottomMargin: 18
                                spacing: 6
                                Repeater {
                                    model: app.accentPresets
                                    Item {
                                        width: 36; height: 36
                                        readonly property bool cur: Qt.colorEqual(page.s.accent, modelData.color)
                                        Rectangle { anchors.fill: parent; radius: 18; color: "transparent"; border.color: parent.cur ? "#FFFFFF" : "transparent"; border.width: 2 }
                                        Rectangle {
                                            anchors.centerIn: parent; width: 28; height: 28; radius: 14
                                            color: modelData.color; border.color: Qt.rgba(1, 1, 1, 0.14)
                                            scale: am.containsMouse ? 1.1 : 1
                                            Behavior on scale { NumberAnimation { duration: 100 } }
                                        }
                                        Clickable { name: modelData.name; round: 14; id: am; anchors.fill: parent; onClicked: app.setAccent(modelData.color) }
                                        Tip { visible: am.containsMouse; text: modelData.name; delay: 400 }
                                    }
                                }
                                Item { width: 8; height: 36 }
                                Btn { implicitHeight: 36; text: "Custom…"; onClicked: { accentSheet.pick = page.s.accent; accentSheet.open() } }
                                Btn { implicitHeight: 36; text: "Reset"; variant: "ghost"; onClicked: app.resetAccent() }
                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }
                            SettingRow { title: "Match the app to my lighting"; text: "The accent colour follows the colour you pick for your devices. With a scene like Rainbow or Aurora, it flows slowly through the scene's colours."
                                Toggle { checked: page.s.followLighting === true; onToggled: (on) => app.setSetting("followLighting", on) } }
                            SettingRow { divider: page.s.windows === true; title: "Draw the app with the graphics card"; text: "Smoother animations. Turn off to draw with the CPU only (uses no GPU at all). Applies the next time the app opens."
                                Toggle { checked: page.s.gpuDrawing === true; onToggled: (on) => app.setSetting("gpuDrawing", on) } }
                            SettingRow { visible: page.s.windows === true; divider: false; title: "TrapShack title bar"; text: "The app draws its own title bar to match. Turn off to use the standard Windows one. Applies the next time the app opens."
                                Toggle { checked: page.s.ownTitleBar === true; onToggled: (on) => app.setSetting("ownTitleBar", on) } }
                        }

                        /* Startup & background */
                        ColumnLayout {
                            visible: page.section === "startup"
                            Layout.fillWidth: true
                            spacing: 0
                            SettingRow {
                                visible: page.s.serviceSupported === true
                                title: "Restore lighting at startup"
                                text: "A tiny background service puts your lighting back when the PC starts and after sleep, without opening the app. It also unlocks motherboard and RAM lighting. Windows asks for permission once.\n" + (page.s.serviceText || "")
                                Toggle { enabled: page.s.serviceBusy !== true; opacity: enabled ? 1 : 0.5; checked: page.s.serviceOn === true; onToggled: (on) => app.setSetting("serviceOn", on) }
                            }
                            SettingRow { title: "Open TrapShack RGB when I sign in"; text: "Starts quietly in the tray. Not needed with the background service on: it keeps your lighting and fans running with the app closed, using far less memory."
                                Toggle { checked: page.s.launchAtLogin === true; onToggled: (on) => app.setSetting("launchAtLogin", on) } }
                            SettingRow { title: "Keep running in the tray when closed"; text: "The close button hides the window instead of exiting, so quick colours stay one click away. Off is lighter: the background service keeps everything running."
                                Toggle { checked: page.s.keepInTray === true; onToggled: (on) => app.setSetting("keepInTray", on) } }
                            SettingRow { divider: false; title: "Welcome guide"; text: "The quick setup from your first start: devices, a look, fans and startup."
                                Btn { text: "Open"; onClicked: app.showWelcome() } }
                        }

                        /* Lighting */
                        ColumnLayout {
                            visible: page.section === "lighting"
                            Layout.fillWidth: true
                            spacing: 0
                            SettingRow { title: "Sync effects across all devices"; text: "Keeps moving effects like Rainbow and Breathing in step on every device, whatever the brand. Uses a little CPU while a moving effect is on, and nothing otherwise. Lian Li wireless devices keep their own timing."
                                Toggle { checked: page.s.syncEffects === true; onToggled: (on) => app.setSetting("syncEffects", on) } }
                            SettingRow { divider: false; title: "Show every effect on every device"; text: "When a device doesn't have an effect built in, TrapShack draws it for that device so everything matches. Turn off to use the closest built-in effect instead, which costs nothing. Scenes are always drawn."
                                Toggle { checked: page.s.fillIn === true; onToggled: (on) => app.setSetting("fillIn", on) } }
                        }

                        /* Fans */
                        ColumnLayout {
                            visible: page.section === "fans"
                            Layout.fillWidth: true
                            spacing: 0
                            SettingRow { title: "Fan control"; text: "TrapShack runs your fans from the background service, so they keep working with the app closed. Off gives every fan back to your motherboard."
                                Toggle { checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on) } }
                            SettingRow { title: "Match fan speeds"; text: "Fans of different sizes and makes spin at the same speed, so they sound like one. Pumps are left alone."
                                Toggle { enabled: app.fansEnabled; opacity: enabled ? 1 : 0.5; checked: app.fanSync; onToggled: (on) => app.setFanSync(on) } }
                            SettingRow { divider: false; title: "Presets, curves and each fan"; text: "Pick Quiet, Balanced or Performance, or shape a fan's own curve, on the Cooling page."
                                Btn { text: "Open Cooling"; onClicked: root.go("fans") } }
                        }

                        /* Coolers & screens */
                        ColumnLayout {
                            visible: page.section === "coolers"
                            Layout.fillWidth: true
                            spacing: 0
                            Repeater {
                                model: screens.coolers
                                SettingRow {
                                    title: modelData.name
                                    text: modelData.control
                                          ? "TrapShack runs its pump, fans and screen." + (modelData.pause_armoury ? " Armoury Crate is paused while it does." : "")
                                          : "Its own software runs it. Turn on control on the Screens page."
                                    Toggle { name: "Pause Armoury Crate for " + modelData.name; visible: modelData.control === true; checked: modelData.pause_armoury === true; onToggled: (on) => screens.pauseArmoury(modelData.key, on) }
                                }
                            }
                            SettingRow {
                                visible: screens.coolers.length === 0
                                title: "No cooler with a screen found"
                                text: screens.reachable ? "Supported coolers show up here by themselves when they're plugged in." : "The background service isn't answering, so coolers can't be shown. Turn on \"Restore lighting at startup\"."
                            }
                            SettingRow { divider: false; title: "Pictures, GIFs and faces"; text: "Choose what each cooler's screen shows, and switch control on or off, on the Screens page."
                                Btn { text: "Open Screens"; onClicked: root.go("screens") } }
                        }

                        /* Other RGB apps */
                        ColumnLayout {
                            visible: page.section === "apps"
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                Layout.fillWidth: true; Layout.bottomMargin: 8
                                wrapMode: Text.WordWrap
                                text: "Other RGB apps running now. Choose Ignore on one you want to keep and it won't be flagged again."
                                color: theme.text2; font.family: theme.body; font.pixelSize: 13; lineHeight: 1.2
                            }
                            SettingRow {
                                visible: app.dynamicLighting
                                title: "Windows Dynamic Lighting is on"
                                text: "It takes over motherboard and other lighting, so some lights may ignore TrapShack RGB. Turn off \"Use Dynamic Lighting on my devices\"."
                                Btn { text: "Open settings"; onClicked: Qt.openUrlExternally("ms-settings:personalization-lighting") }
                            }
                            Repeater {
                                model: app.conflicts
                                SettingRow {
                                    title: modelData.name + (modelData.ignored ? "  ·  ignored" : (!modelData.relevant ? "  ·  doesn't affect this PC's devices" : ""))
                                    text: modelData.text
                                    divider: index < app.conflicts.length - 1
                                    Btn { visible: modelData.canStop && page.s.windows === true; text: "Close it"; variant: "ghost"; onClicked: { confirmSheet.target = modelData; confirmSheet.open() } }
                                    Btn { text: modelData.ignored ? "Stop ignoring" : "Ignore"; variant: modelData.ignored ? "ghost" : "secondary"; onClicked: app.ignoreConflict(modelData.id, !modelData.ignored) }
                                }
                            }
                            ColumnLayout {
                                visible: app.conflicts.length === 0
                                Layout.fillWidth: true
                                Layout.topMargin: 18; Layout.bottomMargin: 18
                                spacing: 8
                                Rectangle {
                                    Layout.alignment: Qt.AlignHCenter
                                    width: 56; height: 56; radius: 28
                                    color: "transparent"; border.color: theme.line
                                    Icon { anchors.centerIn: parent; path: icons.check; size: 24; stroke: 2; color: theme.text }
                                }
                                Text { Layout.alignment: Qt.AlignHCenter; text: "Nothing to worry about"; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.Bold }
                                Text { Layout.alignment: Qt.AlignHCenter; text: "No other RGB apps are running right now."; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                            }
                        }

                        /* Devices & advanced */
                        ColumnLayout {
                            visible: page.section === "devices"
                            Layout.fillWidth: true
                            spacing: 0
                            SettingRow { title: "Rescan devices"; text: "Devices are found automatically when TrapShack RGB starts and when you plug them in. Use this only if something you just connected did not show up."
                                Btn { text: app.userScan ? "Scanning…" : "Rescan"; icon: icons.refresh; onClicked: app.rescan() } }
                            SettingRow { title: "Network and manual devices"; text: "Smart lights and LED controllers on your network or on a serial port (Philips Hue, Nanoleaf, WLED, E1.31 and more)."
                                Btn { text: "Set up"; onClicked: app.openAdvanced("network") } }
                            SettingRow { title: "Supported device list"; text: "See every device family TrapShack RGB knows, and switch off any you never want it to touch."
                                Btn { text: "Open list"; onClicked: app.openAdvanced("supported") } }
                            SettingRow { title: "Engine settings"; text: "Detection, driver and logging options for troubleshooting. Most people never need these."
                                Btn { text: "Open"; onClicked: app.openAdvanced("engine") } }
                            SettingRow { title: "Log"; text: "What the engine is doing right now. Handy when a device is not behaving."
                                Btn { text: "View log"; onClicked: app.openAdvanced("log") } }
                            SettingRow { divider: false; title: "Diagnostics"; text: "Copy a short report (version, background service, fans, coolers and devices) to paste into a message, or save logs and settings to a folder on your Desktop. Your Windows user folder is left out of the report."
                                Btn { text: "Copy"; variant: "primary"; onClicked: app.copyDiagnostics() }
                                Btn { text: "Save folder"; onClicked: app.collectDiagnostics() } }
                        }

                        /* About & updates */
                        ColumnLayout {
                            visible: page.section === "about"
                            Layout.fillWidth: true
                            spacing: 0
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 10; Layout.bottomMargin: 18
                                spacing: 18
                                Rectangle {
                                    width: 76; height: 76; radius: theme.r
                                    color: theme.bg0; border.color: theme.line
                                    LogoMark { anchors.centerIn: parent; width: 64; height: 64; tile: false }
                                }
                                ColumnLayout {
                                    spacing: 3
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 24; font.weight: Font.Bold }
                                        Text { text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: 24; font.weight: Font.Bold }
                                    }
                                    Text { text: "One app for all your RGB.  ·  " + (page.s.version || ""); color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                                    Text { text: "Free software, licensed under the GNU General Public License v2 or later."; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                                }
                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }
                            SettingRow {
                                visible: page.s.windows === true
                                title: "Updates"; text: page.s.updateText || ""
                                Btn { enabled: page.s.updateChecking !== true; text: page.s.updateButton || "Check for updates"; variant: page.s.updateAvailable ? "primary" : "secondary"; onClicked: app.checkUpdates() }
                            }
                            SettingRow { visible: page.s.windows === true; divider: false; title: "Check when the app opens"; text: "Shows what's new and asks before installing. Nothing downloads on its own."
                                Toggle { checked: page.s.autoUpdates === true; onToggled: (on) => app.setSetting("autoUpdates", on) } }
                        }
                    }
                }
            }
        }
    }

    /* Custom accent */
    Sheet {
        id: accentSheet
        property color pick: "#FF2A3D"
        title: "Custom accent colour"
        subtitle: "Pick any colour for the app's highlights."
        ColorPickerBox {
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            value: accentSheet.pick
            onPicked: (c) => accentSheet.pick = c
        }
        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 36; height: 36; radius: 18; color: accentSheet.pick; border.color: theme.lineHi }
            Text { text: accentSheet.pick.toString().toUpperCase(); color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: accentSheet.close() }
            Btn { text: "Use colour"; variant: "primary"; onClicked: { app.setAccent(accentSheet.pick); accentSheet.close() } }
        }
    }

    /* Turning off another app's service */
    Sheet {
        id: confirmSheet
        property var target: null
        title: confirmSheet.target ? "Close " + confirmSheet.target.name + "?" : ""
        subtitle: confirmSheet.target ? "This closes it" + (confirmSheet.target.services !== "" ? ", stops its background service (" + confirmSheet.target.services + ")" + (confirmSheet.target.id === "armourycrate" ? "" : " and sets that to start by hand") : "") + ". Anything that needs it stops working too. " + (confirmSheet.target.id === "armourycrate" ? "Restarting your PC brings it back." : "Uninstalling TrapShack RGB puts the service back.") + " Windows will ask for permission." : ""
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: confirmSheet.close() }
            Btn { text: "Close it"; variant: "danger"; onClicked: { if(confirmSheet.target) app.turnOffConflict(confirmSheet.target.id); confirmSheet.close() } }
        }
    }
}
