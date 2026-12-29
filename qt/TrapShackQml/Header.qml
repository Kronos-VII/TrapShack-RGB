import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Over every page: what it is and how that is doing, then the profile, save, what needs
   a look, and the window buttons. Empty parts drag the window
   (Windows does the moving and snapping) */
Item {
    id: bar
    height: px(81)

    readonly property var titles: ({
        "home":     ["Overview", overall],
        "lighting": ["RGB Lighting", !app.isOn ? "Lights off" : app.targets.length === 0 ? "No lit devices found yet" : app.lookTitle + " on " + app.targets.filter(function(t) { return t.included }).length + " of " + counted(app.targets.length, "device")],
        "fans":     ["Fan & Pump", app.fansProblem !== "" ? "Needs a look" : !app.fansEnabled ? "Your motherboard runs the fans" : root.presetNames[app.fanPreset] + " preset" + (root.fanRpm >= 0 ? " · " + root.speed(root.fanRpm) + " RPM average" : "")],
        "aio":      ["AIO Display", ofScreens(root.aios, "cooler", function(c) { return root.plainName(c.name) })],
        "screens":  ["Temperature Display", ofScreens(root.bars, "display", root.screenSize)],
        "temps":    ["Monitoring", (root.everySensor ? "Every sensor" : root.lately) + " · read every " + (root.refreshSeconds === 1 ? "second" : root.refreshSeconds + " seconds")],
        "devices":  ["Devices", root.connected === 0 ? "Nothing found yet" : (root.connected - root.silent) + " connected" + (root.silent > 0 ? " · " + root.silent + " not answering" : "")],
        "devices-detail": ["Devices", app.device.leds > 0 ? app.device.title + " · " + counted(app.device.leds, "LED") : "Effect, colors & zones"],
        "profiles": ["Profiles", app.profiles.length === 0 ? "None saved yet" : app.profiles.length + " saved" + (profile.active >= 0 ? " · " + app.profiles[profile.active].name + " is on" + (app.profileEdited ? ", changed since" : "") : "")],
        "settings": ["Settings", "Changes are saved straight away"]
    })
    readonly property string overall: root.scanShown ? "Looking for devices" : root.silent > 0 ? counted(root.silent, "device") + " not answering"
        : app.healthText !== "" ? "Something needs a look" : app.updateVersion !== "" ? "Version " + app.updateVersion + " is ready" : root.connected === 0 ? "No devices found yet" : "Everything is running as it should"
    function counted(n, what) { return n + " " + what + (n === 1 ? "" : "s") }
    /* One says what it is, more only how many */
    function ofScreens(list, what, name) {
        if(!screens.reachable) return "The background service isn't running"
        return list.length === 0 ? "No " + what + " found" : list.length > 1 ? counted(list.length, what) : name(list[0]) + " · " + root.coolerState(list[0]).text
    }
    readonly property var now: titles[root.page] || ["Advanced", ""]
    readonly property int news: (app.healthText !== "" ? 1 : 0) + (app.updateVersion !== "" ? 1 : 0)

    function rectOf(item) {
        if(!item || !item.visible) return [0, 0, 0, 0]
        var p = item.mapToItem(root, 0, 0)
        return [p.x, p.y, item.width, item.height]
    }
    function report() { app.setTitleBar(bar.height, [rectOf(profile), rectOf(save), rectOf(play), rectOf(bell), rectOf(minBtn), rectOf(closeBtn)], rectOf(maxBtn)) }
    onWidthChanged: Qt.callLater(report)
    onXChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    ShellArt { anchors.fill: parent; part: ShellArt.Header; accent: theme.bright; unit: root.unit }

    Slashes { x: px(32); y: px(24); size: px(29) }
    Text { x: px(84); y: px(27) - height / 2; width: Math.min(implicitWidth, row.x - x - px(16)); text: bar.now[0]; color: theme.text; font.family: theme.display; font.pixelSize: theme.fontTitle; fontSizeMode: Text.HorizontalFit; minimumPixelSize: px(28); font.weight: Font.Bold; elide: Text.ElideRight }
    Text { x: px(86); y: px(51); width: row.x - x - px(16); text: bar.now[1]; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontTiny; font.weight: Font.DemiBold; font.capitalization: Font.AllUppercase; font.letterSpacing: px(row.x > px(700) ? 4.3 : 1.4); elide: Text.ElideRight }

    RowLayout {
        id: row
        anchors.right: parent.right; anchors.rightMargin: app.customFrame ? px(6) : root.pageMargin
        y: px(38) - height / 2
        spacing: 0
        onWidthChanged: Qt.callLater(bar.report)

        Dropdown {
            id: profile
            Layout.preferredWidth: bar.width < px(1000) ? px(180) : px(243); implicitHeight: px(47)
            Layout.rightMargin: px(23)
            icon: icons.layers; iconSize: px(28)
            Accessible.name: "Profile"
            readonly property int active: app.profiles.findIndex(function(p) { return p.active })
            model: app.profiles.map(function(p) { return { text: p.name, value: p.name } }).concat([{ text: "Manage profiles…", value: "" }])
            currentIndex: active
            displayText: active >= 0 ? app.profiles[active].name : "No Profile"
            onActivated: (i) => {
                var name = model[i].value
                if(name === "") root.go("profiles"); else app.applyProfile(name)
                currentIndex = Qt.binding(function() { return active })
            }
        }
        Tool {
            id: save
            readonly property bool edited: app.profileEdited && profile.active >= 0
            boxed: true; icon: icons.save; tip: edited ? "\u201c" + app.profiles[profile.active].name + "\u201d has changes that aren't saved" : "Save as a Profile"
            onClicked: root.saveLights()
            Rectangle { visible: save.edited; x: parent.width - px(9); y: -px(4); width: px(13); height: width; radius: width / 2; color: theme.bright }
        }
        Tool {
            id: play
            objectName: "gamingView"
            icon: icons.game
            tip: "Gaming View: your temperatures in a small window, and the app out of the way while you play"
            onClicked: app.openGamingView()
            Layout.leftMargin: px(12)
        }
        Tool {
            id: bell
            icon: icons.bell
            tip: bar.news > 0 ? "Something needs a look" : "Nothing new"
            onClicked: news.opened ? news.close() : news.open()
            Layout.leftMargin: px(4)
            Rectangle {
                visible: bar.news > 0; x: parent.width - px(21); y: -px(1); width: px(18); height: width; radius: width / 2; color: theme.accent
                Text { anchors.centerIn: parent; text: bar.news; color: theme.ink; font.family: theme.body; font.pixelSize: theme.fontTiny; font.weight: Font.DemiBold }
            }

            Popup {
                id: news
                y: bell.height + px(10); x: bell.width - width
                width: px(460); padding: px(24)
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                background: Rectangle { radius: theme.rHero; color: theme.bg2; border.color: theme.lineHi }
                enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.move } }
                contentItem: ColumnLayout {
                    spacing: px(20)
                    ColumnLayout {
                        visible: app.healthText !== ""
                        Layout.fillWidth: true
                        spacing: px(15)
                        RowLayout {
                            spacing: px(15)
                            Icon { Layout.alignment: Qt.AlignTop; path: icons.alert; size: px(23); color: theme.warn }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.healthText; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
                        }
                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: px(10)
                            Btn { text: "Hide"; variant: "ghost"; implicitHeight: px(42); onClicked: { app.healthDismiss(); news.close() } }
                            Btn { visible: app.healthSecond !== ""; text: app.healthSecond; implicitHeight: px(42); onClicked: { app.healthRunSecond(); news.close() } }
                            Btn { visible: app.healthAction !== ""; text: app.healthAction; variant: "primary"; implicitHeight: px(42); onClicked: { app.healthRun(); news.close() } }
                        }
                    }
                    Rectangle { visible: app.healthText !== "" && app.updateVersion !== ""; Layout.fillWidth: true; implicitHeight: 1; color: theme.line }
                    RowLayout {
                        visible: app.updateVersion !== ""
                        Layout.fillWidth: true
                        spacing: px(15)
                        Icon { path: icons.refresh; size: px(23); color: theme.accent }
                        Text { Layout.fillWidth: true; text: "Version " + app.updateVersion + " is ready"; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontLarge }
                        Btn { text: "See It"; variant: "primary"; implicitHeight: px(42); onClicked: { app.showUpdate(); news.close() } }
                    }
                    RowLayout {
                        visible: bar.news === 0
                        spacing: px(15)
                        Icon { path: icons.check; size: px(23); color: theme.good }
                        Text { text: "Everything is running as it should."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge }
                    }
                }
            }
        }

        Rectangle { visible: app.customFrame; Layout.leftMargin: px(11); Layout.rightMargin: px(7); implicitWidth: 1; implicitHeight: px(32); color: Qt.rgba(1, 1, 1, 0.17) }
        WindowButton { id: minBtn; visible: app.customFrame; tip: "Minimize"; icon: icons.minimize; onClicked: app.minimize() }
        WindowButton { id: maxBtn; visible: app.customFrame; name: app.maximized ? "Restore" : "Maximize"; icon: app.maximized ? icons.restore : icons.maximize; forcedHover: app.maxHover; onClicked: app.toggleMaximize() }
        WindowButton { id: closeBtn; visible: app.customFrame; tip: "Close"; icon: icons.close; danger: true; onClicked: app.closeWindow() }
    }

    component Tool: Item {
        id: tool
        property string icon
        property string tip
        property bool boxed: false
        signal clicked()
        implicitWidth: px(50); implicitHeight: px(47)
        Surface { visible: tool.boxed; look: SurfaceArt.Button; hovered: tm.containsMouse; pressed: tm.pressed }
        Rectangle { visible: !tool.boxed; anchors.fill: parent; radius: theme.r; color: tm.containsMouse ? theme.lift : "transparent" }
        Icon { anchors.centerIn: parent; path: tool.icon; size: px(27); stroke: 1.7; color: theme.text }
        Clickable { id: tm; name: tool.tip; round: theme.r; anchors.fill: parent; onClicked: tool.clicked() }
        Tip { visible: tm.containsMouse; text: tool.tip; delay: 400 }
    }
}
