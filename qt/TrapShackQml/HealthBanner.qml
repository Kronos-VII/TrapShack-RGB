import QtQuick
import QtQuick.Layouts

Card {
    implicitHeight: 54
    radius: 16

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16; anchors.rightMargin: 10
        spacing: 12
        Rectangle {
            width: 28; height: 28; radius: 9
            color: Qt.rgba(0.98, 0.75, 0.14, 0.12)
            Icon { anchors.centerIn: parent; path: icons.alert; size: 15; stroke: 2; color: "#FBBF24" }
        }
        Text {
            Layout.fillWidth: true
            text: app.healthText
            elide: Text.ElideRight
            color: theme.text; font.family: theme.body; font.pixelSize: 13.5; font.weight: Font.Medium
        }
        Btn { visible: app.healthSecond !== ""; text: app.healthSecond; variant: "ghost"; implicitHeight: 34; onClicked: app.healthRunSecond() }
        Btn { visible: app.healthAction !== ""; text: app.healthAction; variant: "secondary"; implicitHeight: 34; onClicked: app.healthRun() }
        Rectangle {
            width: 30; height: 30; radius: 9
            color: closeMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
            Icon { anchors.centerIn: parent; path: "M7 7l10 10M17 7L7 17"; size: 14; stroke: 2; color: theme.text2 }
            MouseArea { id: closeMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.healthDismiss() }
        }
    }
}
