import QtQuick
import QtQuick.Layouts

/* A fan in the list: its name, how it's run, and its speed. The one open
   on the right has a thin accent bar at its edge */
Rectangle {
    id: row

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: row.clicked()
    Keys.onReturnPressed: row.clicked()
    Keys.onEnterPressed: row.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: row.fan ? row.fan.name : ""
    Accessible.onPressAction: row.clicked()
    property var fan
    property bool selected: false
    signal clicked()
    readonly property string modeText: !fan ? "" : fan.gpu && fan.cardAuto ? "Graphics driver"
                                      : fan.mode === "curve" ? "Custom curve" : fan.mode === "fixed" ? "Fixed " + Math.round(fan.fixed) + "%"
                                      : fan.mode === "auto" ? "Motherboard" : "Preset"

    implicitHeight: 64
    radius: theme.r
    color: selected ? theme.lift : (m.containsMouse ? theme.hover : "transparent")
    border.color: selected ? theme.lineHi : theme.line
    Behavior on color { ColorAnimation { duration: 100 } }
    Rectangle { visible: row.selected; width: 2; height: 24; anchors.verticalCenter: parent.verticalCenter; color: theme.accent }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16; anchors.rightMargin: 16
        spacing: 14
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            RowLayout {
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; text: row.fan ? row.fan.name : ""; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Text {
                    text: row.fan && row.fan.hasRpm && row.fan.rpm >= 0 ? String(Math.round(row.fan.rpm)) + " RPM" : ""
                    color: theme.text; font.family: theme.mono; font.pixelSize: 14
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text { text: row.modeText; color: theme.muted; font.family: theme.body; font.pixelSize: 11 }
                Rectangle {
                    Layout.fillWidth: true; height: 2
                    color: Qt.rgba(1, 1, 1, 0.07)
                    Rectangle {
                        height: parent.height
                        width: parent.width * Math.max(0, Math.min(1, (row.fan ? row.fan.percent : 0) / 100))
                        color: theme.text2
                        Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
                    }
                }
                Text {
                    text: row.fan && row.fan.percent >= 0 && !(row.fan.gpu && row.fan.cardAuto) ? Math.round(row.fan.percent) + "%" : "Auto"
                    color: theme.text2; font.family: theme.mono; font.pixelSize: 11
                    Layout.preferredWidth: 36; horizontalAlignment: Text.AlignRight
                }
            }
        }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: row.clicked() }
    FocusRing { round: theme.r }
}
