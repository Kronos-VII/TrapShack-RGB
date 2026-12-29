import QtQuick
import QtQuick.Controls.Basic
import TrapShack 1.0

/* A text box in the app's style */
TextField {
    id: field
    implicitHeight: px(46)
    leftPadding: px(15); rightPadding: px(15)
    color: theme.text
    font.family: theme.body; font.pixelSize: theme.fontLarge
    placeholderTextColor: theme.muted
    selectByMouse: true
    selectionColor: theme.tint(0.5); selectedTextColor: theme.text
    background: Item {
        Surface { look: SurfaceArt.Field; hovered: field.hovered; edge: field.activeFocus ? theme.accent : "transparent" }
    }
}
