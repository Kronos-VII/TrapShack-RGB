import QtQuick
import QtQuick.Controls.Basic

/* A hint on hover, dressed to match the cards instead of the plain white box. visible says
   when it is wanted; only then is it made, as nearly every control has one and few are read. Put it in
   what it explains, never straight in a row or column: it would take a place there */
Loader {
    id: hint
    property string text
    property int delay: 400
    active: visible
    sourceComponent: ToolTip {
        id: tip
        parent: hint.parent
        text: hint.text
        delay: hint.delay
        width: hint.width > 0 ? hint.width : implicitWidth
        Component.onCompleted: open()
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.quick } }
        padding: px(10); leftPadding: px(13); rightPadding: px(13)
        contentItem: Text {
            text: tip.text
            color: theme.text
            font.family: theme.body; font.pixelSize: theme.fontText
            wrapMode: Text.WordWrap
        }
        background: Rectangle { color: theme.bg2; radius: theme.r; border.width: 1; border.color: theme.lineHi }
    }
}
