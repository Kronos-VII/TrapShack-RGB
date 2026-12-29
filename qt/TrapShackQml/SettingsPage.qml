import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Settings: the sections on the left, the open one on the right */
Item {
    id: page
    objectName: "settingsPage"
    readonly property var s: app.settings
    readonly property var sections: [
        { id: "general",    name: "General",         icon: icons.settings },
        { id: "appearance", name: "Appearance",      icon: icons.colour },
        { id: "service",    name: "Startup & Service", icon: icons.power },
        { id: "hardware",   name: "Hardware",        icon: icons.cpu },
        { id: "apps",       name: "Other Apps",      icon: icons.alert },
        { id: "updates",    name: "App Updates",     icon: icons.refresh },
        { id: "firmware",   name: "Device Updates",  icon: icons.arrowDown },
        { id: "advanced",   name: "Advanced",        icon: icons.sliders },
        { id: "about",      name: "About",           icon: icons.info }
    ].filter(function(x) { return x.id !== "updates" || page.s.windows === true })

    /* The app asks for some by older names */
    function known(id) {
        var now = { startup: "service", coolers: "hardware", devices: "hardware" }[id] || id
        return sections.some(function(x) { return x.id === now }) ? now : "general"
    }
    property string section: known(app.uiSetting("settings_section", "general"))
    function show(id) { section = known(id); app.setUiSetting("settings_section", section) }
    onSectionChanged: { flick.contentY = 0; if(section === "apps") app.refreshConflicts(); if(section === "firmware") app.readFirmware() }
    Component.onCompleted: if(section === "firmware") app.readFirmware()
    Connections { target: app; function onSettingsSectionRequested(id) { page.show(id) } }
    /* Back from Windows' own settings, or from closing another app */
    Connections { target: Qt.application; function onStateChanged() { if(Qt.application.state === Qt.ApplicationActive && page.visible && page.section === "apps") app.refreshConflicts() } }
    Connections { target: root; function onSettingsAsked(id) { page.show(id) } }

    RowLayout {
        width: Math.min(parent.width - root.pageMargin * 2, root.pageMax)
        x: (parent.width - width) / 2; y: px(13)
        height: parent.height - root.pageFoot - px(13)
        spacing: theme.gap

        Card {
            id: list
            Layout.preferredWidth: page.width < px(1101) ? px(256) : px(266)
            Layout.fillHeight: true
            ColumnLayout {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: px(13)
                spacing: px(5)
                Repeater {
                    model: page.sections
                    Item {
                        id: item
                        readonly property bool sel: page.section === modelData.id
                        Layout.fillWidth: true
                        /* All of them fit, however low the window */
                        implicitHeight: Math.min(px(54), (list.height - px(20)) / page.sections.length - px(5))
                        Rectangle {
                            visible: opacity > 0; opacity: item.sel ? 1 : 0
                            Behavior on opacity { NumberAnimation { duration: theme.move } }
                            anchors.fill: parent; radius: theme.r; color: theme.lift; border.color: theme.lineHi
                            Rectangle { y: px(12); width: px(3); height: parent.height - px(24); radius: 1; color: theme.bright }
                        }
                        Rectangle { visible: !item.sel && sm.containsMouse; anchors.fill: parent; radius: theme.r; color: theme.hover }
                        Icon { x: px(18); anchors.verticalCenter: parent.verticalCenter; path: modelData.icon; size: px(26); stroke: 1.7; color: item.sel || sm.containsMouse ? theme.text : theme.soft }
                        Text { x: px(59); width: parent.width - x - px(8); anchors.verticalCenter: parent.verticalCenter; text: modelData.name; color: item.sel || sm.containsMouse ? theme.text : theme.soft; font.family: theme.body; font.pixelSize: theme.fontLarge; font.weight: item.sel ? Font.DemiBold : Font.Medium; elide: Text.ElideRight }
                        Clickable { id: sm; name: modelData.name; round: theme.r; anchors.fill: parent; onClicked: page.show(modelData.id) }
                    }
                }
            }
        }

        /* Only its own content scrolls; the list stays put */
        Card {
            Layout.fillWidth: true; Layout.fillHeight: true
            Flickable {
                id: flick
                anchors.fill: parent; anchors.margins: 1
                contentWidth: width
                contentHeight: sec.implicitHeight + px(36)
                interactive: contentHeight > height + 1
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    contentItem: Rectangle { implicitWidth: px(5); radius: 2; color: theme.thumb }
                }
                ColumnLayout {
                    id: sec
                    x: px(31); y: px(23); width: flick.width - px(61)
                    spacing: 0

                    Heading { text: page.sections.find(function(x) { return x.id === page.section }).name }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: px(15); implicitHeight: 1; color: theme.line }

                    Section {
                        visible: page.section === "general"
                        Group {
                            title: "Window"
                            SettingRow { title: "Close to System Tray"; text: "The close button hides the window. Temperatures, profiles, cooling and lights stay one click away."
                                Toggle { name: "Close to System Tray"; checked: page.s.keepInTray === true; onToggled: (on) => app.setSetting("keepInTray", on) } }
                            SettingRow { divider: false; title: "Show System Tray Icon"; text: page.s.keepInTray === true ? "Always there while the close button hides the window." : "Temperatures, profiles, cooling and lights next to the clock while the app is open."
                                Toggle { name: "Show System Tray Icon"; enabled: page.s.keepInTray !== true; opacity: enabled ? 1 : 0.4; checked: page.s.trayIcon === true; onToggled: (on) => app.setSetting("trayIcon", on) } }
                        }
                        Group {
                            title: "Readings"
                            SettingRow { title: "Temperature Unit"; text: "For the whole app. What a cooler or display shows is chosen with its layout."
                                Dropdown {
                                    implicitWidth: px(200)
                                    Accessible.name: "Temperature Unit"
                                    model: [ { text: "Celsius (°C)", value: false }, { text: "Fahrenheit (°F)", value: true } ]
                                    currentIndex: root.fahrenheit ? 1 : 0
                                    onActivated: (i) => { root.fahrenheit = model[i].value; app.setUiSetting("fahrenheit", root.fahrenheit) }
                                } }
                            SettingRow { divider: false; title: "Sensor Refresh Rate"; text: "How often temperatures and speeds are read while you look at them."
                                Dropdown {
                                    implicitWidth: px(200)
                                    Accessible.name: "Sensor Refresh Rate"
                                    model: [ { text: "1 Second", value: 1 }, { text: "2 Seconds", value: 2 }, { text: "5 Seconds", value: 5 } ]
                                    currentIndex: Math.max(0, model.findIndex(function(m) { return m.value === root.refreshSeconds }))
                                    onActivated: (i) => { root.refreshSeconds = model[i].value; app.setUiSetting("refresh_seconds", root.refreshSeconds) }
                                } }
                        }
                        Group {
                            title: "Extras"
                            SettingRow { visible: page.s.windows === true; title: "Gaming View with Your Games"; text: "When a game that has a profile starts, the app makes way for the small temperature window, and comes back when the game closes."
                                Toggle { name: "Gaming View with Your Games"; property bool on: app.uiSetting("gaming_with_games", false); checked: on; onToggled: (now) => { on = now; app.setUiSetting("gaming_with_games", now) } } }
                            SettingRow { divider: false; title: "Welcome Guide"; text: "The quick setup from your first start: devices, a look, fans and startup."
                                Btn { text: "Open"; onClicked: app.showWelcome() } }
                        }
                    }

                    Section {
                        visible: page.section === "appearance"
                        Group {
                            title: "Color"
                            SettingRow {
                                title: "Accent Color"
                                text: "Colors the whole app. Black and red is the TrapShack default."
                                divider: false
                            }
                            Flow {
                                Layout.fillWidth: true
                                Layout.bottomMargin: px(23)
                                spacing: px(8)
                                Repeater {
                                    model: app.accentPresets
                                    Item {
                                        width: px(46); height: px(46)
                                        readonly property bool cur: Qt.colorEqual(page.s.accent, modelData.color)
                                        Rectangle { anchors.fill: parent; radius: px(23); color: "transparent"; border.color: parent.cur ? "#FFFFFF" : "transparent"; border.width: 2 }
                                        Rectangle {
                                            anchors.centerIn: parent; width: px(36); height: px(36); radius: px(18)
                                            color: modelData.color; border.color: Qt.rgba(1, 1, 1, 0.14)
                                            scale: am.containsMouse ? 1.1 : 1
                                            Behavior on scale { NumberAnimation { duration: theme.quick } }
                                        }
                                        Clickable { name: modelData.name; round: px(18); id: am; anchors.fill: parent; onClicked: app.setAccent(modelData.color) }
                                        Tip { visible: am.containsMouse; text: modelData.name; delay: 400 }
                                    }
                                }
                                Item { width: px(10); height: px(46) }
                                Btn { implicitHeight: px(46); text: "Custom…"; onClicked: { accentSheet.pick = page.s.accent; accentSheet.open() } }
                                Btn { implicitHeight: px(46); text: "Reset"; variant: "ghost"; onClicked: app.resetAccent() }
                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }
                            SettingRow { divider: false; title: "Match App to Lighting"; text: "The accent color follows the color you pick for your devices. With a scene like Rainbow or Aurora, it flows slowly through the scene's colors."
                                Toggle { checked: page.s.followLighting === true; onToggled: (on) => app.setSetting("followLighting", on) } }
                        }
                        Group {
                            title: "App Window"
                            SettingRow { divider: page.s.windows === true; title: "Hardware Acceleration"; text: "Smoother animations. Turn off to draw with the CPU only (uses no GPU at all). Applies the next time the app opens."
                                Toggle { checked: page.s.gpuDrawing === true; onToggled: (on) => app.setSetting("gpuDrawing", on) } }
                            SettingRow { visible: page.s.windows === true; divider: false; title: "TrapShack Title Bar"; text: "The app draws its own title bar to match. Turn off to use the standard Windows one. Applies the next time the app opens."
                                Toggle { checked: page.s.ownTitleBar === true; onToggled: (on) => app.setSetting("ownTitleBar", on) } }
                        }
                    }

                    Section {
                        visible: page.section === "service"
                        Group {
                            title: "Startup"
                            SettingRow { title: "Start with Windows"; text: "Opens quietly in the tray when you sign in. Not needed with the background service on."
                                Toggle { name: "Start with Windows"; checked: page.s.launchAtLogin === true; onToggled: (on) => app.setSetting("launchAtLogin", on) } }
                            SettingRow { divider: false; title: "Startup Profile"; text: app.profiles.some(function(p) { return p.startup }) ? "\u201c" + app.profiles.find(function(p) { return p.startup }).name + "\u201d comes on with the PC." : "Your last look comes on with the PC."
                                Btn { text: "Profiles"; onClicked: root.go("profiles") } }
                        }
                        Group {
                            title: "Service"
                            SettingRow {
                                visible: page.s.serviceSupported === true
                                title: "Background Service"
                                text: "Puts your lighting back when the PC starts and after sleep, and runs fans, coolers and screens with the app closed. It also unlocks motherboard and RAM lighting. Windows asks for permission once."
                                Toggle { enabled: page.s.serviceBusy !== true; opacity: enabled ? 1 : 0.4; checked: page.s.serviceOn === true; onToggled: (on) => app.setSetting("serviceOn", on) }
                            }
                            SettingRow { title: "Service Status"; text: page.s.serviceText || ""
                                StatusDot { text: app.serviceOn ? "Active" : "Off"; shade: app.serviceOn ? theme.good : theme.muted } }
                            SettingRow { divider: false; title: "Fans, Coolers & Screens"; text: screens.reachable ? "The service is answering." : "The service isn't answering, so coolers and screens can't be shown."
                                StatusDot { text: screens.reachable ? "Answering" : "No answer"; shade: screens.reachable ? theme.good : theme.warn } }
                        }
                    }

                    Section {
                        visible: page.section === "hardware"
                        Group {
                            title: "Coolers & Screens"
                            visible: screens.coolers.length > 0
                            Repeater {
                                model: screens.coolers.length
                                SettingRow {
                                    readonly property var c: root.aios.concat(screens.coolers.filter(function(s) { return s.pump_floor === undefined }))[index] || ({ key: "", name: "" })
                                    readonly property bool bar: c.pump_floor === undefined
                                    divider: index < screens.coolers.length - 1
                                    title: bar ? root.barName(c.key) : root.aioName(c.key)
                                    text: c.control ? (bar ? "TrapShack runs this screen." : "TrapShack runs its screen, and its pump and VRM fan once you switch them on in Fan & Pump." + (c.pause_armoury ? " Armoury Crate is paused while it does." : "")) : "Its own software runs it. Switch on TrapShack Control on its page."
                                    Btn { text: "Open"; onClicked: root.openScreen(bar ? "screens" : "aio", c.key) }
                                }
                            }
                        }
                        Group {
                            title: "Devices"
                            SettingRow { title: "Rescan Devices"; text: "Devices are found when TrapShack RGB starts and when you plug them in. Use this only if something you just connected did not show up."
                                Btn { text: app.userScan ? "Looking…" : "Rescan"; icon: icons.refresh; enabled: !app.userScan; onClicked: app.rescan() } }
                            SettingRow { title: "Network & Manual Devices"; text: "Smart lights and LED controllers on your network or on a serial port (Philips Hue, Nanoleaf, WLED, E1.31 and more)."
                                Btn { text: "Set Up"; onClicked: app.openAdvanced("network") } }
                            SettingRow { divider: false; title: "Supported Devices"; text: "See every device family TrapShack RGB knows, and switch off any you never want it to touch."
                                Btn { text: "Open List"; onClicked: app.openAdvanced("supported") } }
                        }
                    }

                    Section {
                        visible: page.section === "apps"
                        Text {
                            Layout.fillWidth: true; Layout.topMargin: px(18); Layout.bottomMargin: px(10)
                            wrapMode: Text.WordWrap
                            text: "Other RGB apps running now. Choose Ignore on one you want to keep and it won't be flagged again."
                            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; lineHeight: 1.2
                        }
                        Group {
                            title: "Running Now"
                            visible: app.dynamicLighting || app.conflicts.length > 0
                            SettingRow {
                                visible: app.dynamicLighting
                                divider: app.conflicts.length > 0
                                title: "Windows Dynamic Lighting Is On"
                                text: "It takes over motherboard and other lighting, so some lights may ignore TrapShack RGB. Turn off \"Use Dynamic Lighting on my devices\"."
                                Btn { text: "Open Settings"; onClicked: Qt.openUrlExternally("ms-settings:personalization-lighting") }
                            }
                            Repeater {
                                model: app.conflicts
                                SettingRow {
                                    title: modelData.name + (modelData.ignored ? "  ·  ignored" : (!modelData.relevant ? "  ·  doesn't affect this PC's devices" : ""))
                                    text: modelData.text
                                    divider: index < app.conflicts.length - 1
                                    Btn { visible: modelData.canStop && page.s.windows === true; text: "Close App"; variant: "ghost"; onClicked: { confirmSheet.target = modelData; confirmSheet.open() } }
                                    Btn { text: modelData.ignored ? "Stop Ignoring" : "Ignore"; variant: modelData.ignored ? "ghost" : "secondary"; onClicked: app.ignoreConflict(modelData.id, !modelData.ignored) }
                                }
                            }
                        }
                        ColumnLayout {
                            visible: app.conflicts.length === 0
                            Layout.fillWidth: true
                            Layout.topMargin: px(23); Layout.bottomMargin: px(23)
                            spacing: px(10)
                            Rectangle {
                                Layout.alignment: Qt.AlignHCenter
                                width: px(72); height: px(72); radius: px(36)
                                color: "transparent"; border.color: theme.line
                                Icon { anchors.centerIn: parent; path: icons.check; size: px(31); stroke: 2; color: theme.text }
                            }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: "No Conflicts"; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontHead; font.weight: Font.Bold }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: "No other RGB apps are running right now."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
                        }
                    }

                    Section {
                        visible: page.section === "updates"
                        Group {
                            title: "TrapShack RGB"
                            SettingRow {
                                title: page.s.version || ""; text: page.s.updateText || ""
                                Btn { enabled: page.s.updateChecking !== true; text: page.s.updateButton || "Check for Updates"; variant: page.s.updateAvailable ? "primary" : "secondary"; onClicked: app.checkUpdates() }
                            }
                            SettingRow { divider: false; title: "Check for Updates at Startup"; text: "Shows what's new and asks before installing. Nothing downloads on its own."
                                Toggle { checked: page.s.autoUpdates === true; onToggled: (on) => app.setSetting("autoUpdates", on) } }
                        }
                    }

                    Section {
                        visible: page.section === "firmware"
                        Group {
                            title: "Fan Controllers & Coolers"
                            SettingRow {
                                title: "Versions"
                                text: "The version each one runs. TrapShack only reads it: updates are made with the maker's own tool or app, and never start by themselves."
                                divider: app.firmware.length > 0
                                Btn { text: app.firmwareReading ? "Reading…" : "Refresh"; icon: icons.refresh; enabled: !app.firmwareReading; onClicked: app.readFirmware() }
                            }
                            Repeater {
                                model: app.firmware
                                SettingRow {
                                    title: modelData.name
                                    text: modelData.text
                                    divider: index < app.firmware.length - 1
                                    /* The dots and the buttons stand under each other */
                                    ColumnLayout {
                                        id: standing
                                        readonly property int remaining: 135 - screens.asusSeconds     // ASUS's checker answers about then
                                        Layout.preferredWidth: px(150); Layout.maximumWidth: px(150)
                                        spacing: px(8)
                                        StatusDot {
                                            text: modelData.standing === "older" ? "Update Available" : modelData.standing === "current" ? "Up to Date" : "Can't Compare"
                                            shade: modelData.standing === "older" ? theme.warn : modelData.standing === "current" ? theme.good : theme.muted
                                        }
                                        Text { visible: modelData.ask === "asking"
                                               text: standing.remaining > 90 ? "About 2 minutes left" : standing.remaining > 60 ? "About 1½ minutes left" : standing.remaining > 0 ? "About " + Math.ceil(standing.remaining / 10) * 10 + " seconds left" : "Waiting for ASUS…"
                                               color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall }
                                        Track { visible: modelData.ask === "asking"; Layout.fillWidth: true; part: Math.min(0.97, screens.asusSeconds / 135) }
                                    }
                                    Btn { visible: modelData.page !== "" && modelData.update === ""; Layout.preferredWidth: px(156); text: "Maker's Page"; variant: "ghost"; onClicked: Qt.openUrlExternally(modelData.page) }
                                    Btn { visible: modelData.ask === "ready" || modelData.ask === "done"; enabled: modelData.ask === "ready"; Layout.preferredWidth: px(156); text: enabled ? "Check Now" : "Checked"; onClicked: app.askAsus() }
                                    Btn { visible: modelData.update !== ""; Layout.preferredWidth: px(156); text: modelData.standing === "older" ? "Update…" : "Find Update…"; variant: modelData.standing === "older" ? "primary" : "secondary"; onClicked: { updateSheet.device = modelData; updateSheet.look(); updateSheet.open() } }
                                }
                            }
                        }
                        Text {
                            visible: app.firmware.length === 0 && !app.firmwareReading
                            Layout.fillWidth: true; Layout.topMargin: px(18)
                            text: "No fan controllers or coolers found."
                            color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText
                        }
                    }

                    Section {
                        visible: page.section === "advanced"
                        Group {
                            title: "Troubleshooting"
                            SettingRow { title: "Engine Settings"; text: "Detection, driver and logging options for troubleshooting. Most people never need these."
                                Btn { text: "Open"; onClicked: app.openAdvanced("engine") } }
                            SettingRow { title: "Log"; text: "What the engine is doing right now. Handy when a device is not behaving."
                                Btn { text: "View Log"; onClicked: app.openAdvanced("log") } }
                            SettingRow { divider: false; title: "Diagnostics"; text: "Copy a short report (version, background service, fans, coolers and devices) to paste into a message, or save logs and settings to a folder on your Desktop. Your Windows user folder is left out of the report."
                                Btn { text: "Copy"; onClicked: app.copyDiagnostics() }
                                Btn { text: "Save Folder"; onClicked: app.collectDiagnostics() } }
                        }
                    }

                    Section {
                        visible: page.section === "about"
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: px(26); Layout.bottomMargin: px(6)
                            spacing: px(23)
                            LogoArt { look: LogoArt.Badge; accent: theme.accent; implicitWidth: px(92); implicitHeight: px(92) }
                            ColumnLayout {
                                spacing: px(4)
                                RowLayout {
                                    spacing: px(8)
                                    Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontFigure; font.weight: Font.Bold }
                                    Text { text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: theme.fontFigure; font.weight: Font.Bold }
                                }
                                Text { text: "One app for all your RGB.  ·  " + (page.s.version || ""); color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
                            }
                        }
                        Group {
                            title: "This App"
                            SettingRow { title: "What's New"; text: "Every version and what changed in it. Opens in your browser."
                                Btn { text: "Open"; onClicked: Qt.openUrlExternally("https://github.com/Kronos-VII/TrapShack-RGB/releases") } }
                            SettingRow { title: "License"; text: "Free software, under the GNU General Public License v2 or later."
                                Btn { text: "Read"; onClicked: app.openDocument("LICENSE.txt") } }
                            SettingRow { divider: false; title: "Credits"; text: "The projects and people whose work is part of this app."
                                Btn { text: "Read"; onClicked: app.openDocument("NOTICE.txt") } }
                        }
                    }
                }
            }
        }
    }

    component Section: ColumnLayout { Layout.fillWidth: true; spacing: 0 }

    /* Settings that belong together, in a box under what they are about */
    component Group: ColumnLayout {
        id: group
        property string title
        default property alias rows: inside.data
        Layout.fillWidth: true; Layout.topMargin: px(17)
        spacing: px(7)
        Text { text: group.title; color: theme.muted; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
        Rectangle {
            Layout.fillWidth: true; Layout.leftMargin: -px(14); Layout.rightMargin: -px(14)
            implicitHeight: inside.implicitHeight
            radius: theme.rTile; color: "transparent"; border.color: theme.line
            ColumnLayout { id: inside; x: px(14); width: parent.width - px(28); spacing: 0 }
        }
    }

    /* Custom accent */
    Sheet {
        id: accentSheet
        property color pick: theme.accent
        title: "Custom Accent Color"
        subtitle: "Pick any color for the app's highlights."
        ColorPickerBox {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: px(307); Layout.preferredHeight: px(307)
            value: accentSheet.pick
            onPicked: (c) => accentSheet.pick = c
        }
        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: px(46); height: px(46); radius: px(23); color: accentSheet.pick; border.color: theme.lineHi }
            HexField { id: accentCode; value: accentSheet.pick; onPicked: (c) => accentSheet.pick = c }
            Dropper { implicitWidth: px(46); implicitHeight: accentCode.height; onPicked: (c) => accentSheet.pick = c }
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: accentSheet.close() }
            Btn { text: "Use Color"; variant: "primary"; onClicked: { app.setAccent(accentSheet.pick); accentSheet.close() } }
        }
    }

    /* Before a firmware update: what will happen, and what has to be closed */
    Sheet {
        id: updateSheet
        objectName: "updateSheet"
        property var device: ({ name: "", update: "", route: "tool" })
        readonly property string maker: device.route === "armoury" ? "Armoury Crate" : "L-Connect 3"
        property string problem: ""
        function look() { problem = app.firmwareObstacle(device.route) }
        panelWidth: px(691)
        title: updateSheet.device.route === "tool" ? "Update " + updateSheet.device.name + "?" : "Look for an update in " + updateSheet.maker + "?"
        subtitle: "Only worth doing if something doesn't work right. " + (updateSheet.device.route === "armoury" ? "An update may not be possible to undo, and one that fails can damage the cooler."
                 : "Lian Li says an update can't be undone, and that updating often can damage the hardware.")
        Repeater {
            model: [
                "TrapShack RGB closes and a small guide opens. Your lights stay as they are or go off until it's over.",
                "Your fans go back to the motherboard and your cooler to a safe speed. Fans and pump may slow down or stop during an update, so close games first."
            ].concat(updateSheet.device.route === "armoury" ? [
                "You open Armoury Crate just for this. TrapShack stays off your devices until you say you're done, then takes them back and shows the version.",
                "If TrapShack doesn't know a new version yet, it leaves the cooler alone until TrapShack itself is updated. Armoury Crate runs it until then."
            ] : updateSheet.device.route === "lconnect" ? [
                "You open L-Connect 3 just for this and quit it afterwards. TrapShack stays off your devices until you say you're done."
            ] : [
                "Connect only this Lian Li controller, as Lian Li asks. You download its update tool from Lian Li's page and run it; TrapShack stays off your devices until you're done, then reads the new version."
            ]).concat(updateSheet.device.route === "tool" && app.firmware.some(function(d) { return d.name === "Lian Li wireless fans" }) ? [ "Lian Li says to unbind its wireless devices before any update. You pair them again afterwards." ] : [])
            RowLayout {
                Layout.fillWidth: true
                spacing: px(13)
                Rectangle { Layout.alignment: Qt.AlignTop; Layout.topMargin: px(9); implicitWidth: px(8); implicitHeight: px(8); radius: px(4); color: theme.accent }
                Text { Layout.fillWidth: true; text: modelData; wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText; lineHeight: 1.2 }
            }
        }
        Text {
            visible: updateSheet.problem !== ""
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: updateSheet.problem
            color: theme.warn; font.family: theme.body; font.pixelSize: theme.fontText
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: px(10)
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: updateSheet.close() }
            Btn { visible: updateSheet.problem !== ""; text: "Check Again"; onClicked: updateSheet.look() }
            Btn { visible: updateSheet.problem === ""; text: "Close & Continue"; variant: "primary"; onClicked: updateSheet.problem = app.updateFirmware(updateSheet.device.update) }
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
            Btn { text: "Close App"; variant: "danger"; onClicked: { if(confirmSheet.target) app.turnOffConflict(confirmSheet.target.id); confirmSheet.close() } }
        }
    }
}
