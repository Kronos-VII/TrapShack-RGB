import QtQuick
import QtQuick.Layouts

/* A fan in the list: spinning, its speed, and how it's run */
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
    readonly property color tone: fan && fan.pump ? Qt.lighter(theme.accent, 1.2) : theme.accent
    readonly property string modeText: !fan ? "" : fan.gpu && fan.cardAuto ? "Graphics driver"
                                      : fan.mode === "curve" ? "Custom curve" : fan.mode === "fixed" ? "Fixed " + Math.round(fan.fixed) + "%"
                                      : fan.mode === "auto" ? "Motherboard" : "Preset"

    implicitHeight: 76
    radius: 18
    color: selected ? theme.cardHi : (m.containsMouse ? Qt.rgba(0.08, 0.08, 0.10, 0.72) : theme.card)
    border.color: selected ? theme.tint(0.55) : (m.containsMouse ? theme.lineHi : theme.line)
    Behavior on color { ColorAnimation { duration: 140 } }
    Behavior on border.color { ColorAnimation { duration: 140 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12; anchors.rightMargin: 16
        spacing: 14
        SpinningFan { size: 50; rpm: row.fan ? row.fan.rpm : 0; color: row.tone }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            RowLayout {
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; text: row.fan ? row.fan.name : ""; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Text {
                    text: row.fan && row.fan.hasRpm && row.fan.rpm >= 0 ? Math.round(row.fan.rpm).toLocaleString(Qt.locale(), "f", 0) + " RPM" : ""
                    color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; font.features: { "tnum": 1 }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text { text: row.modeText; color: theme.muted; font.family: theme.body; font.pixelSize: 11 }
                Rectangle {
                    Layout.fillWidth: true; height: 4; radius: 2
                    color: Qt.rgba(1, 1, 1, 0.07)
                    Rectangle {
                        height: parent.height; radius: 2
                        width: parent.width * Math.max(0, Math.min(1, (row.fan ? row.fan.percent : 0) / 100))
                        color: row.tone
                        Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
                    }
                }
                Text {
                    text: row.fan && row.fan.percent >= 0 && !(row.fan.gpu && row.fan.cardAuto) ? Math.round(row.fan.percent) + "%" : "Auto"
                    color: theme.text2; font.family: theme.body; font.pixelSize: 11; font.features: { "tnum": 1 }
                    Layout.preferredWidth: 30; horizontalAlignment: Text.AlignRight
                }
            }
        }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: row.clicked() }
    FocusRing { round: 18 }
}
