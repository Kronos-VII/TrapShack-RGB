import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Over every page: what it is, then the profile, save, what needs
   a look, and the window buttons. Empty parts drag the window
   (Windows does the moving and snapping) */
Item {
    id: bar
    height: 80

    readonly property var titles: ({
        "home":     ["Overview", "System status, temperature and connected devices."],
        "lighting": ["RGB Lighting", "Customize lighting effects, colors and device synchronization."],
        "fans":     ["Fan & Pump", "Control fan curves, pump speed and cooling profiles."],
        "aio":      ["AIO Display", "Customize the screen on your liquid cooler."],
        "screens":  ["Temperature Display", "Design and customize your external temperature display."],
        "temps":    ["Monitoring", "Real-time system performance, temperatures and sensors."],
        "devices":  ["Devices", "Manage and view all connected RGB and cooling devices."],
        "devices-detail": ["Devices", "One device: its own effect, colors and zones."],
        "settings": ["Settings", "Application, appearance and hardware configuration."]
    })
    readonly property var now: titles[root.page] || ["Advanced", ""]
    readonly property bool news: app.healthText !== "" || app.updateVersion !== ""

    function rectOf(item) {
        if(!item || !item.visible) return [0, 0, 0, 0]
        var p = item.mapToItem(root, 0, 0)
        return [p.x, p.y, item.width, item.height]
    }
    function report() { app.setTitleBar(bar.height, [rectOf(profile), rectOf(save), rectOf(bell), rectOf(minBtn), rectOf(closeBtn)], rectOf(maxBtn)) }
    onWidthChanged: Qt.callLater(report)
    onXChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    Column {
        anchors.left: parent.left; anchors.leftMargin: root.pageMargin + 4
        anchors.right: parent.right; anchors.rightMargin: root.pageMargin
        y: 14
        spacing: 1
        Row {
            spacing: 10
            Slashes { size: 18; anchors.verticalCenter: parent.verticalCenter }
            Text { width: Math.min(implicitWidth, bar.width - row.width - root.pageMargin * 2 - 48); text: bar.now[0]; color: theme.text; font.family: theme.display; font.pixelSize: 26; font.weight: Font.Bold; elide: Text.ElideRight }
        }
        Text { width: parent.width - row.width - 16; visible: text !== ""; text: bar.now[1]; color: theme.text2; font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight }
    }

    RowLayout {
        id: row
        anchors.right: parent.right; anchors.rightMargin: app.customFrame ? 6 : root.pageMargin
        y: 18
        spacing: 4
        onWidthChanged: Qt.callLater(bar.report)

        Dropdown {
            id: profile
            Layout.preferredWidth: bar.width < 760 ? 138 : bar.width < 900 ? 160 : 216
            Layout.rightMargin: 8
            icon: icons.looks
            Accessible.name: "Profile"
            readonly property int active: app.profiles.findIndex(function(p) { return p.active })
            model: app.profiles.map(function(p) { return { text: p.name, value: p.name } }).concat([{ text: "Manage profiles…", value: "" }])
            currentIndex: active
            displayText: active >= 0 ? app.profiles[active].name : "No profile on"
            onActivated: (i) => {
                var name = model[i].value
                if(name === "") root.openSettings("profiles"); else app.applyProfile(name)
                currentIndex = Qt.binding(function() { return active })
            }
        }
        Tool { id: save; boxed: true; icon: icons.save;  tip: "Save these lights as a profile"; onClicked: root.saveLights() }
        Rectangle { Layout.leftMargin: 8; Layout.rightMargin: 4; implicitWidth: 1; implicitHeight: 24; color: theme.line }
        Tool {
            id: bell
            icon: icons.bell
            tip: bar.news ? "Something needs a look" : "Nothing new"
            onClicked: news.opened ? news.close() : news.open()
            Rectangle { visible: bar.news; x: parent.width - 14; y: 6; width: 8; height: 8; radius: 4; color: theme.accent; border.color: theme.bg0 }

            Popup {
                id: news
                y: bell.height + 8; x: bell.width - width
                width: 360; padding: 20
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                background: Rectangle { radius: theme.rHero; color: theme.bg2; border.color: theme.lineHi }
                enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.move } }
                contentItem: ColumnLayout {
                    spacing: 16
                    ColumnLayout {
                        visible: app.healthText !== ""
                        Layout.fillWidth: true
                        spacing: 12
                        RowLayout {
                            spacing: 12
                            Icon { Layout.alignment: Qt.AlignTop; path: icons.alert; size: 18; color: theme.warn }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.healthText; color: theme.text; font.family: theme.body; font.pixelSize: 14 }
                        }
                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: 8
                            Btn { text: "Hide"; variant: "ghost"; implicitHeight: 32; onClicked: { app.healthDismiss(); news.close() } }
                            Btn { visible: app.healthSecond !== ""; text: app.healthSecond; implicitHeight: 32; onClicked: { app.healthRunSecond(); news.close() } }
                            Btn { visible: app.healthAction !== ""; text: app.healthAction; variant: "primary"; implicitHeight: 32; onClicked: { app.healthRun(); news.close() } }
                        }
                    }
                    Rectangle { visible: app.healthText !== "" && app.updateVersion !== ""; Layout.fillWidth: true; implicitHeight: 1; color: theme.line }
                    RowLayout {
                        visible: app.updateVersion !== ""
                        Layout.fillWidth: true
                        spacing: 12
                        Icon { path: icons.refresh; size: 18; color: theme.accent }
                        Text { Layout.fillWidth: true; text: "Version " + app.updateVersion + " is ready"; color: theme.text; font.family: theme.body; font.pixelSize: 14 }
                        Btn { text: "See it"; variant: "primary"; implicitHeight: 32; onClicked: { app.showUpdate(); news.close() } }
                    }
                    RowLayout {
                        visible: !bar.news
                        spacing: 12
                        Icon { path: icons.check; size: 18; color: theme.good }
                        Text { text: "Everything is running as it should."; color: theme.text2; font.family: theme.body; font.pixelSize: 14 }
                    }
                }
            }
        }

        Item { visible: app.customFrame; implicitWidth: 6 }
        WindowButton { id: minBtn; visible: app.customFrame; tip: "Minimise"; icon: icons.minimize; onClicked: app.minimize() }
        WindowButton { id: maxBtn; visible: app.customFrame; icon: app.maximized ? icons.restore : icons.maximize; forcedHover: app.maxHover; onClicked: app.toggleMaximize() }
        WindowButton { id: closeBtn; visible: app.customFrame; tip: "Close"; icon: icons.close; danger: true; onClicked: app.closeWindow() }
    }

    component Tool: Item {
        id: tool
        property string icon
        property string tip
        property bool boxed: false
        signal clicked()
        implicitWidth: 36; implicitHeight: 36
        Surface { visible: tool.boxed; look: SurfaceArt.Button; hovered: tm.containsMouse; pressed: tm.pressed }
        Rectangle { visible: !tool.boxed; anchors.fill: parent; radius: theme.r; color: tm.containsMouse ? theme.lift : "transparent" }
        Icon { anchors.centerIn: parent; path: tool.icon; size: 20; stroke: 1.6; color: theme.text }
        Clickable { id: tm; name: tool.tip; round: theme.r; anchors.fill: parent; onClicked: tool.clicked() }
        Tip { visible: tm.containsMouse; text: tool.tip; delay: 400 }
    }
}
