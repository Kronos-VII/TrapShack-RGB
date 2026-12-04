import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* The window's title bar: brand, a status pill, window buttons.
   Empty parts drag the window (Windows does the moving and snapping) */
Item {
    id: bar
    height: 48

    function rectOf(item) {
        if(!item || !item.visible) return [0, 0, 0, 0]
        var p = item.mapToItem(root, 0, 0)
        return [p.x, p.y, item.width, item.height]
    }
    function report() {
        app.setTitleBar(bar.height,
                        [rectOf(panelBtn), rectOf(pill), rectOf(updateChip), rectOf(minBtn), rectOf(closeBtn)],
                        rectOf(maxBtn))
    }
    onWidthChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        spacing: 10

        /* Collapse the sidebar to icons */
        Rectangle {
            id: panelBtn
            width: 34; height: 34; radius: 10
            color: pm.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
            Icon { anchors.centerIn: parent; path: icons.panel; size: 17; color: pm.containsMouse ? theme.text : theme.text2 }
            MouseArea {
                id: pm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                onClicked: { root.compact = !root.compact; app.setUiSetting("sidebar_compact", root.compact) }
            }
        }

        Image { source: "qrc:/images/logo.png"; Layout.preferredWidth: 24; Layout.preferredHeight: 24; smooth: true; mipmap: true }
        Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.Bold }
        Text { text: "RGB"; color: theme.muted; font.family: theme.display; font.pixelSize: 16; font.weight: Font.Bold; Layout.leftMargin: -6 }

        Item { Layout.fillWidth: true }

        /* Status: all good, or how many things need a look */
        Rectangle {
            id: pill
            readonly property bool problem: app.healthText !== ""
            implicitHeight: 30
            implicitWidth: pillRow.implicitWidth + 24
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
                    color: pill.problem ? "#FBBF24" : "#4ADE80"
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite; running: pill.problem
                        NumberAnimation { to: 0.3; duration: 900; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1.0; duration: 900; easing.type: Easing.InOutSine }
                    }
                }
                Text {
                    text: pill.problem ? "1 thing needs a look" : (app.scanning ? "Scanning for devices…" : "Everything's working")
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
                            Icon { anchors.centerIn: parent; path: icons.alert; size: 15; stroke: 2; color: "#FBBF24" }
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

        Item { Layout.fillWidth: true }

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

        /* Window buttons */
        RowLayout {
            visible: app.customFrame
            spacing: 0
            Layout.alignment: Qt.AlignTop
            WindowButton { id: minBtn; icon: icons.minimize; onClicked: app.minimize() }
            WindowButton { id: maxBtn; icon: app.maximized ? icons.restore : icons.maximize; forcedHover: app.maxHover; onClicked: app.toggleMaximize() }
            WindowButton { id: closeBtn; icon: icons.close; danger: true; onClicked: app.closeWindow() }
        }
    }
}
