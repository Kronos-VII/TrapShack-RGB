import QtQuick
import QtQuick.Layouts

/* One effect or look as a card: a glowing orb beside its name and line.
   The card that's playing gets a fine accent edge and a "Playing" tag */
Rectangle {
    id: card

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: card.title
    Accessible.onPressAction: card.clicked()
    property int effect
    property color tint
    property int brightness: 100
    property int speed: 50
    property string title
    property string detail
    property bool active: false
    signal clicked()

    implicitHeight: 104
    radius: 22

    /* Lifts a touch on hover and eases in on arrival */
    transform: Translate { y: (m.containsMouse ? -2 : 0) + arrive.y; Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } } }
    Item { id: arrive; visible: false; y: 10 }
    opacity: 0
    ParallelAnimation {
        running: true
        NumberAnimation { target: arrive.parent; property: "opacity"; from: 0; to: 1; duration: 260; easing.type: Easing.OutCubic }
        NumberAnimation { target: arrive; property: "y"; from: 10; to: 0; duration: 320; easing.type: Easing.OutCubic }
    }
    color: m.containsMouse ? theme.cardHi : theme.card
    border.color: active ? theme.tint(0.65) : (m.containsMouse ? theme.lineHi : theme.line)
    Behavior on color { ColorAnimation { duration: 150 } }
    Behavior on border.color { ColorAnimation { duration: 150 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10; anchors.rightMargin: 18
        spacing: 12
        EffectFrame {
            Layout.preferredWidth: 84; Layout.preferredHeight: 84
            radius: 42
            glow: true
            effect: card.effect; color: card.tint; brightness: card.brightness; speed: card.speed
            animate: card.active || m.containsMouse
            scale: m.containsMouse ? 1.05 : 1
            Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { Layout.fillWidth: true; text: card.title; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Rectangle {
                    visible: card.active
                    implicitWidth: playText.implicitWidth + 16; implicitHeight: 20; radius: 10
                    color: theme.tint(0.16)
                    Text { id: playText; anchors.centerIn: parent; text: "Playing"; color: Qt.lighter(theme.soft, 1.35); font.family: theme.body; font.pixelSize: 10; font.weight: Font.Bold }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: card.detail !== ""
                text: card.detail
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                color: theme.text2; font.family: theme.body; font.pixelSize: 12; lineHeight: 1.15
            }
        }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: card.clicked() }
    FocusRing { round: 22 }
}
