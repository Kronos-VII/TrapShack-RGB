import QtQuick
import QtQuick.Layouts
import TrapShack 1.0
import QtQuick.Controls.Basic

/* The bar across the top: the mark, the pages, then status, update,
   Settings and the window buttons. A thin accent line sits under the open
   page and slides to the next one. Narrow windows show the pages as icons.
   Empty parts drag the window (Windows does the moving and snapping) */
Item {
    id: bar
    height: 56
    readonly property bool compact: width < 960

    /* The pages, in order; Ctrl+1..6 follow it */
    readonly property var pages: [
        { label: "Home",     icon: icons.home,    page: "home",     show: true },
        { label: "Lighting", icon: icons.effects, page: "lighting", show: true },
        { label: "Cooling",  icon: icons.fan,     page: "fans",     show: true },
        { label: "Screens",  icon: icons.screen,  page: "screens",  show: screens.any },
        { label: "Devices",  icon: icons.devices, page: "devices",  show: true },
        { label: "Temps",    icon: icons.temp,    page: "temps",    show: true }
    ]
    function opens(p) { return root.page === p || root.page.indexOf(p + "-") === 0 }

    function rectOf(item) {
        if(!item || !item.visible) return [0, 0, 0, 0]
        var p = item.mapToItem(root, 0, 0)
        return [p.x, p.y, item.width, item.height]
    }
    function report() {
        var holes = [rectOf(pill), rectOf(updateChip), rectOf(powerBtn), rectOf(settingsTab), rectOf(minBtn), rectOf(closeBtn)]
        for(var i = 0; i < tabs.count; i++) holes.push(rectOf(tabs.itemAt(i)))
        app.setTitleBar(bar.height, holes, rectOf(maxBtn))
    }
    onWidthChanged: Qt.callLater(report)
    onXChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    RowLayout {
        id: row
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.right: windowButtons.visible ? windowButtons.left : parent.right
        anchors.rightMargin: windowButtons.visible ? 4 : 12
        anchors.leftMargin: 20
        spacing: 8

        LogoMark { Layout.preferredWidth: 28; Layout.preferredHeight: 28; Layout.rightMargin: bar.compact ? 8 : 20 }

        Repeater {
            id: tabs
            model: bar.pages
            Tab {
                visible: modelData.show
                label: modelData.label; icon: modelData.icon; page: modelData.page; shortcut: index + 1
                onWidthChanged: Qt.callLater(bar.report)
                onVisibleChanged: Qt.callLater(bar.report)
            }
        }

        Item { Layout.fillWidth: true }

        /* Status: all good, or how many things need a look */
        Rectangle {
            id: pill
            readonly property bool problem: app.healthText !== ""
            implicitHeight: 28
            implicitWidth: pillRow.implicitWidth + 20
            radius: theme.rSmall
            color: pillMouse.containsMouse ? theme.bg2 : "transparent"
            onVisibleChanged: Qt.callLater(bar.report)
            onWidthChanged: Qt.callLater(bar.report)
            RowLayout {
                id: pillRow
                anchors.centerIn: parent
                spacing: 8
                Rectangle { width: 6; height: 6; radius: 3; color: pill.problem ? theme.warn : theme.good }
                Text {
                    text: pill.problem ? "1 issue" : (root.scanShown ? "Scanning…" : "All good")
                    color: pill.problem ? theme.text : theme.text2
                    font.family: theme.body; font.pixelSize: 12; font.weight: Font.Medium
                }
                Icon { visible: pill.problem; path: icons.chevron; size: 12; stroke: 2.2; color: theme.text2 }
            }
            MouseArea { id: pillMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: pill.problem ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: if(pill.problem) healthPopup.open() }

            Popup {
                id: healthPopup
                y: pill.height + 8
                x: (pill.width - width) / 2
                width: 400
                padding: 18
                background: Rectangle { radius: theme.r; color: theme.bg2; border.color: theme.lineHi }
                enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 130 } }
                contentItem: ColumnLayout {
                    spacing: 14
                    RowLayout {
                        spacing: 10
                        Rectangle {
                            width: 30; height: 30; radius: 9
                            color: Qt.rgba(0.98, 0.75, 0.14, 0.12)
                            Icon { anchors.centerIn: parent; path: icons.alert; size: 15; stroke: 2; color: theme.warn }
                        }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.healthText; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                    }
                    RowLayout {
                        Layout.alignment: Qt.AlignRight
                        spacing: 8
                        Btn { text: "Hide"; variant: "ghost"; implicitHeight: 34; onClicked: { app.healthDismiss(); healthPopup.close() } }
                        Btn { visible: app.healthSecond !== ""; text: app.healthSecond; implicitHeight: 34; onClicked: { app.healthRunSecond(); healthPopup.close() } }
                        Btn { visible: app.healthAction !== ""; text: app.healthAction; variant: "primary"; implicitHeight: 34; onClicked: { app.healthRun(); healthPopup.close() } }
                    }
                }
            }
        }

        Rectangle {
            id: updateChip
            visible: app.updateVersion !== ""
            implicitHeight: 28; implicitWidth: updText.implicitWidth + 20; radius: theme.rSmall
            color: um.containsMouse ? theme.hover : "transparent"
            border.color: theme.lineHi
            onVisibleChanged: Qt.callLater(bar.report)
            Text { id: updText; anchors.centerIn: parent; text: "Update " + app.updateVersion; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
            Clickable { name: "See the update"; round: 12; id: um; anchors.fill: parent; onClicked: app.showUpdate() }
        }

        /* The lights on and off: crimson while they're on */
        Item {
            id: powerBtn
            Layout.fillHeight: true
            implicitWidth: 42
            activeFocusOnTab: true
            Keys.onSpacePressed: app.power()
            Keys.onReturnPressed: app.power()
            Accessible.role: Accessible.Button
            Accessible.name: app.isOn ? "Turn the lights off" : "Turn the lights on"
            Accessible.onPressAction: app.power()
            Rectangle {
                anchors.centerIn: parent
                width: 32; height: 32; radius: theme.r
                color: pm.containsMouse ? theme.bg2 : "transparent"
                Icon { anchors.centerIn: parent; path: icons.power; size: 18; stroke: 2; color: app.isOn ? theme.accent : theme.text2 }
            }
            FocusRing { round: theme.r; anchors.topMargin: 12; anchors.bottomMargin: 12 }
            MouseArea { id: pm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.power() }
            Tip { visible: pm.containsMouse; text: app.isOn ? "Turn the lights off" : "Turn the lights on"; delay: 300 }
        }

        Tab { id: settingsTab; label: "Settings"; icon: icons.settings; page: "settings"; iconOnly: true }

    }

    /* The line under the open page */
    Rectangle {
        id: underline
        readonly property Item under: {
            for(var i = 0; i < tabs.count; i++) { var t = tabs.itemAt(i); if(t && t.visible && bar.opens(t.page)) return t }
            return bar.opens("settings") ? settingsTab : null
        }
        visible: under !== null
        y: bar.height - height
        height: 2
        color: theme.accent
        x: under ? row.x + under.x + 12 : 0
        width: under ? under.width - 24 : 0
        Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }

    /* Its edge toward the pages */
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.line; z: -1 }

    /* One page in the bar: its name, or its icon when narrow */
    component Tab: Item {
        id: tab
        property string label
        property string icon
        property string page
        property int shortcut: 0
        property bool iconOnly: false
        readonly property bool active: bar.opens(page)
        readonly property bool showIcon: iconOnly || bar.compact
        Layout.fillHeight: true
        implicitWidth: (showIcon ? 18 : name.implicitWidth) + 24

        activeFocusOnTab: true
        Keys.onSpacePressed: root.go(tab.page)
        Keys.onReturnPressed: root.go(tab.page)
        Accessible.role: Accessible.PageTab
        Accessible.name: tab.label
        Accessible.selected: tab.active
        Accessible.onPressAction: root.go(tab.page)

        Text {
            id: name
            visible: !tab.showIcon
            anchors.centerIn: parent
            text: tab.label
            color: tab.active || tm.containsMouse ? theme.text : theme.text2
            font.family: theme.body; font.pixelSize: 14; font.weight: tab.active ? Font.DemiBold : Font.Medium
        }
        Icon {
            visible: tab.showIcon
            anchors.centerIn: parent
            path: tab.icon; size: 18; stroke: 1.8
            color: tab.active || tm.containsMouse ? theme.text : theme.text2
        }
        FocusRing { round: theme.r; anchors.topMargin: 10; anchors.bottomMargin: 10 }
        MouseArea { id: tm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go(tab.page) }
        Tip { visible: tm.containsMouse && (tab.showIcon || tab.shortcut > 0); text: tab.label + (tab.shortcut > 0 ? "  (Ctrl+" + tab.shortcut + ")" : "  (Ctrl+,)"); delay: 300 }
    }

    /* Window buttons: pinned to the corner, so they can never be pushed off */
    RowLayout {
        id: windowButtons
        visible: app.customFrame
        anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
        spacing: 0
        WindowButton { id: minBtn; tip: "Minimise"; icon: icons.minimize; onClicked: app.minimize() }
        WindowButton { id: maxBtn; icon: app.maximized ? icons.restore : icons.maximize; forcedHover: app.maxHover; onClicked: app.toggleMaximize() }
        WindowButton { id: closeBtn; tip: "Close"; icon: icons.close; danger: true; onClicked: app.closeWindow() }
    }
}
