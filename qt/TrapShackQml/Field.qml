import QtQuick
import QtQuick.Controls.Basic
import TrapShack 1.0

/* A text box in the app's style */
TextField {
    id: field
    implicitHeight: 38
    leftPadding: 12; rightPadding: 12
    color: theme.text
    font.family: theme.body; font.pixelSize: 14
    placeholderTextColor: theme.muted
    selectByMouse: true
    selectionColor: theme.tint(0.5); selectedTextColor: theme.text
    background: Item {
        Surface { look: SurfaceArt.Field; hovered: field.hovered; edge: field.activeFocus ? theme.accent : "transparent" }
    }
}
