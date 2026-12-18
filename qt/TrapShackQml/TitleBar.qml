import QtQuick
import QtQuick.Layouts
import TrapShack 1.0
import QtQuick.Controls.Basic

/* A thin strip over the pages: status, update, window buttons.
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
                        [rectOf(pill), rectOf(updateChip), rectOf(minBtn), rectOf(closeBtn)],
                        rectOf(maxBtn))
    }
    onWidthChanged: Qt.callLater(report)
    onXChanged: Qt.callLater(report)
    Component.onCompleted: Qt.callLater(report)

    RowLayout {
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.right: windowButtons.visible ? windowButtons.left : parent.right
        anchors.rightMargin: windowButtons.visible ? 4 : 12
        anchors.leftMargin: 24
        spacing: 8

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
            color: um.containsMouse ? theme.bg2 : theme.bg1
            onVisibleChanged: Qt.callLater(bar.report)
            Text { id: updText; anchors.centerIn: parent; text: "Update " + app.updateVersion; color: theme.text; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold }
            Clickable { name: "See the update"; round: 12; id: um; anchors.fill: parent; onClicked: app.showUpdate() }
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
