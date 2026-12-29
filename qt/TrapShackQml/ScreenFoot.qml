import QtQuick
import QtQuick.Layouts

/* What you see is only a preview until this puts it on the screen */
RowLayout {
    id: foot
    property var desk
    property var ed
    signal preview()
    signal save()
    readonly property bool tight: parent !== null && parent.width < px(1200)
    Layout.fillWidth: true
    spacing: px(tight ? 10 : 18)
    RowLayout {
        spacing: px(8)
        FootBtn { icon: icons.undo; tip: "Undo  (Ctrl+Z)"; enabled: foot.ed.past.length > 0; onClicked: foot.ed.undo() }
        FootBtn { icon: icons.redo; tip: "Redo  (Ctrl+Y)"; enabled: foot.ed.future.length > 0; onClicked: foot.ed.redo() }
    }
    FootBtn { text: "Reset"; icon: foot.tight ? "" : icons.refresh; implicitWidth: px(foot.tight ? 92 : 130); tip: "Back to what is on the screen now"; enabled: foot.desk.waiting || foot.ed.past.length > 0; onClicked: foot.ed.reset() }
    FootBtn { text: "Preview"; icon: foot.tight ? "" : icons.eye; implicitWidth: px(foot.tight ? 108 : 152); onClicked: foot.preview() }
    ScreenNews { Layout.fillWidth: true; Layout.minimumWidth: 0; desk: foot.desk }
    FootBtn { text: "Save as Template"; icon: foot.tight ? "" : icons.layers; implicitWidth: px(foot.tight ? 176 : 205); enabled: foot.desk.tab === "face"; onClicked: foot.save() }
    FootBtn { text: "Apply to Cooler"; icon: icons.check; variant: "primary"; implicitWidth: px(204); enabled: foot.desk.sendable; onClicked: foot.desk.show() }
    component FootBtn: Btn { implicitHeight: px(42); iconSize: px(25) }
}
