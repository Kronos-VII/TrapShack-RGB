import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* One effect or look: its symbol, its name and a line about it. The one
   that's playing wears a fine accent edge */
Rectangle {
    id: card
    property int effect
    property color tint
    property string title
    property string detail
    property bool active: false
    signal clicked()

    implicitHeight: 76
    radius: 18
    color: active ? theme.tint(0.09) : (m.containsMouse ? theme.cardHi : theme.card)
    border.color: active ? theme.tint(0.45) : (m.containsMouse ? theme.lineHi : theme.line)
    Behavior on color { ColorAnimation { duration: 140 } }
    Behavior on border.color { ColorAnimation { duration: 140 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14; anchors.rightMargin: 16
        spacing: 14
        EffectLogo {
            Layout.preferredWidth: 48; Layout.preferredHeight: 48
            effect: card.effect; color: card.tint
            animate: root.inFront && (card.active || m.containsMouse)
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { Layout.fillWidth: true; text: card.title; color: theme.text; font.family: theme.display; font.pixelSize: 16; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                visible: card.detail !== ""
                text: card.detail
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                color: theme.text2; font.family: theme.body; font.pixelSize: 12
            }
        }
    }
    Clickable { id: m; name: card.title; round: 18; anchors.fill: parent; onClicked: card.clicked() }
}
