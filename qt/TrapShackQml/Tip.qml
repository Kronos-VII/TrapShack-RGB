import QtQuick
import QtQuick.Controls.Basic

/* A hint on hover, dressed to match the cards instead of the plain white box */
ToolTip {
    id: tip
    delay: 400
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.quick } }
    padding: 8; leftPadding: 10; rightPadding: 10
    contentItem: Text {
        text: tip.text
        color: theme.text
        font.family: theme.body; font.pixelSize: 13
        wrapMode: Text.WordWrap
    }
    background: Rectangle { color: theme.bg2; radius: theme.r; border.width: 1; border.color: theme.lineHi }
}
