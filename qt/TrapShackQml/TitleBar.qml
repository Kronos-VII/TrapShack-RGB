import QtQuick
import QtQuick.Layouts
import TrapShack 1.0
import QtQuick.Controls.Basic

/* The window's title bar: brand, a status pill, window buttons.
   Empty parts drag the window (Windows does the moving and snapping) */
Item {
    id: bar
    height: 72

    function rectOf(item) {
        if(!item || !item.visible) return [0, 0, 0, 0]
        var p = item.mapToItem(root, 0, 0)
        return [p.x, p.y, item.width, item.height]
    }
    function report() {
        app.setTitleBar(bar.height,
                        [rectOf(capsule), rectOf(pill), rectOf(updateChip), rectOf(settingsBtn), rectOf(minBtn), rectOf(closeBtn)],
                        rectOf(maxBtn))
    }
    onWidthChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    /* Narrow windows: the tabs show icons only (the current one keeps its
       name), then the name next to the logo goes */
    readonly property bool compact: bar.width < 1300
    readonly property bool tight: bar.width < 960

    RowLayout {
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.right: windowButtons.visible ? windowButtons.left : parent.right
        anchors.rightMargin: windowButtons.visible ? 4 : 12
        anchors.leftMargin: bar.tight ? 14 : 22
        spacing: bar.tight ? 6 : 10

        LogoMark { Layout.preferredWidth: 30; Layout.preferredHeight: 30 }
        Text { visible: !bar.tight; text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.Bold }
        Text { visible: !bar.tight; text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: 17; font.weight: Font.Bold; Layout.leftMargin: -6 }

        Item { Layout.fillWidth: true; Layout.minimumWidth: 12 }

        /* Navigation capsule */
        Rectangle {
            id: capsule
            implicitHeight: 48
            implicitWidth: navRow.implicitWidth + 10
            radius: 24
            color: Qt.rgba(0.08, 0.08, 0.10, 0.80)
            border.color: Qt.rgba(1, 1, 1, 0.08)
            onWidthChanged: Qt.callLater(bar.report)
            GlassSheen { strength: 0.9 }
            RowLayout {
                id: navRow
                anchors.centerIn: parent
                spacing: 2
                NavPill { compact: bar.compact; label: "Home";    icon: icons.home;    page: "home"; shortcut: 1 }
                NavPill { compact: bar.compact; label: "Effects"; icon: icons.effects; page: "effects"; shortcut: 2 }
                NavPill { compact: bar.compact; label: "Colour";  icon: icons.colour;  page: "colour"; shortcut: 3 }
                NavPill { compact: bar.compact; label: "Looks";   icon: icons.looks;   page: "looks"; shortcut: 4 }
                NavPill { compact: bar.compact; label: "Devices"; icon: icons.devices; page: "devices"; shortcut: 5; badge: app.deviceCount > 0 ? String(app.deviceCount) : "" }
                NavPill { compact: bar.compact; label: "Fans";    icon: icons.fan;     page: "fans"; shortcut: 6 }
                NavPill { compact: bar.compact; label: "Screens"; icon: icons.screen;  page: "screens"; shortcut: 7 }
            }
        }

        Item { Layout.fillWidth: true; Layout.minimumWidth: 12 }

        /* Status: all good, or how many things need a look */
        Rectangle {
            id: pill
            readonly property bool problem: app.healthText !== ""
            implicitHeight: 30
            /* Wide enough for every label, so the tabs never shift when it changes */
            implicitWidth: Math.max(pillRow.implicitWidth + 24, 112)
            radius: 15
            color: pillMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.045)
            border.color: problem ? Qt.rgba(0.98, 0.75, 0.14, 0.35) : theme.line
            onVisibleChanged: Qt.callLater(bar.report)
            onWidthChanged: Qt.callLater(bar.report)
            RowLayout {
                id: pillRow
                anchors.centerIn: parent
                spacing: 8
                Rectangle {
                    width: 7; height: 7; radius: 3.5
                    color: pill.problem ? theme.warn : theme.good
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite; running: pill.problem && Qt.application.state === Qt.ApplicationActive
                        NumberAnimation { to: 0.3; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1.0; duration: 900; easing.type: Easing.InOutSine }
                    }
                }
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
                background: Rectangle { radius: 16; color: "#121217"; border.color: theme.lineHi }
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
            implicitHeight: 30; implicitWidth: updText.implicitWidth + 24; radius: 15
            color: um.containsMouse ? theme.tint(0.22) : theme.tint(0.12)
            border.color: theme.tint(0.35)
            onVisibleChanged: Qt.callLater(bar.report)
            Text { id: updText; anchors.centerIn: parent; text: "Update " + app.updateVersion; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
            MouseArea { id: um; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.showUpdate() }
        }

        Rectangle {
            id: settingsBtn
            width: 38; height: 38; radius: 19
            readonly property bool active: root.page === "settings"
            color: active ? "#F2F2F5" : (sm.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : "transparent")
            border.color: active ? "transparent" : theme.line
            Icon { anchors.centerIn: parent; path: icons.settings; size: 16; color: parent.active ? "#0B0B0F" : theme.text2 }
            MouseArea { id: sm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.go("settings") }
            ToolTip.visible: sm.containsMouse
            ToolTip.text: "Settings (Ctrl+,)"
            ToolTip.delay: 400
        }

    }

    /* Window buttons: pinned to the corner, so they can never be pushed off */
    RowLayout {
        id: windowButtons
        visible: app.customFrame
        anchors.right: parent.right; anchors.top: parent.top
        spacing: 0
        WindowButton { id: minBtn; tip: "Minimise"; icon: icons.minimize; onClicked: app.minimize() }
        WindowButton { id: maxBtn; icon: app.maximized ? icons.restore : icons.maximize; forcedHover: app.maxHover; onClicked: app.toggleMaximize() }
        WindowButton { id: closeBtn; tip: "Close"; icon: icons.close; danger: true; onClicked: app.closeWindow() }
    }
}
