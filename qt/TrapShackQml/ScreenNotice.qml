import QtQuick
import QtQuick.Layouts

/* What is in the way of a cooler or screen that isn't answering: almost
   always another app holding it */
Card {
    id: notice
    property var desk
    readonly property var c: desk.cooler
    readonly property bool silent: c !== null && c.state !== "ready" && c.state !== "standby"
    readonly property bool taken: notice.desk.screenUsable && c.screen_taken === true
    readonly property bool armoury: c !== null && c.state === "no_answer" && !notice.desk.screenOnly && notice.desk.armouryRunning
    visible: silent || taken
    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + 24
    edge: Qt.rgba(0.98, 0.75, 0.14, 0.35)
    RowLayout {
        id: row
        anchors.left: parent.left; anchors.right: parent.right; anchors.leftMargin: 16; anchors.rightMargin: 12; y: 12
        spacing: 12
        Icon { path: icons.alert; size: 18; color: theme.warn }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: notice.taken ? (notice.c.pause_armoury ? "Another program keeps taking this screen. Close other cooler or screen apps."
                                                         : "Another program keeps taking this screen, most likely Armoury Crate. Pause it in Display Settings.")
                : notice.armoury ? "Armoury Crate is running and is in the way of this cooler. Pause it and let TrapShack run the cooler instead: it comes back when you switch control off."
                : notice.c && notice.c.state === "no_answer" && !notice.desk.screenOnly ? "The cooler isn't replying. If another cooler app is open, close it; TrapShack tries again every few seconds."
                : notice.desk.status + "."
            color: theme.text2; font.family: theme.body; font.pixelSize: 14
        }
        Btn { visible: notice.armoury; text: "Pause Armoury Crate"; implicitHeight: 32; onClicked: { screens.pauseArmoury(notice.desk.key, true); if(!notice.desk.controlled) notice.desk.control(true) } }
    }
}
