import QtQuick
import QtQuick.Layouts

Rectangle {
    implicitHeight: 58
    radius: 16
    color: Qt.rgba(0.96, 0.62, 0.04, 0.10)
    border.color: Qt.rgba(0.96, 0.62, 0.04, 0.35)

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16; anchors.rightMargin: 10
        spacing: 12
        Rectangle {
            width: 32; height: 32; radius: 10
            color: Qt.rgba(0.96, 0.62, 0.04, 0.18)
            Icon { anchors.centerIn: parent; path: icons.alert; size: 18; color: "#F59E0B" }
        }
        Text {
            Layout.fillWidth: true
            text: app.healthText
            elide: Text.ElideRight
            color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.Medium
        }
        Btn { visible: app.healthSecond !== ""; text: app.healthSecond; variant: "ghost"; implicitHeight: 36; onClicked: app.healthRunSecond() }
        Btn { visible: app.healthAction !== ""; text: app.healthAction; variant: "primary"; implicitHeight: 36; onClicked: app.healthRun() }
        Rectangle {
            width: 32; height: 32; radius: 10
            color: closeMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
            Text { anchors.centerIn: parent; text: "✕"; color: theme.text2; font.pixelSize: 13 }
            MouseArea { id: closeMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.healthDismiss() }
        }
    }
}
