import QtQuick
import QtQuick.Layouts

/* What you see is only a preview until this puts it on the screen */
RowLayout {
    id: foot
    property var desk
    property var ed
    signal preview()
    signal save()
    Layout.fillWidth: true
    spacing: px(18)
    FootBtn { text: "Reset"; icon: icons.undo; implicitWidth: px(130); tip: "Back to what is on the screen now"; enabled: foot.desk.waiting || foot.ed.past.length > 0; onClicked: foot.ed.reset() }
    FootBtn { text: "Preview"; icon: icons.eye; implicitWidth: px(152); onClicked: foot.preview() }
    ScreenNews { Layout.fillWidth: true; Layout.minimumWidth: 0; desk: foot.desk }
    FootBtn { text: "Save as Template"; icon: icons.layers; implicitWidth: px(205); enabled: foot.desk.tab === "face"; onClicked: foot.save() }
    FootBtn { text: "Apply to Cooler"; icon: icons.check; variant: "primary"; implicitWidth: px(204); enabled: foot.desk.sendable; onClicked: foot.desk.show() }
    component FootBtn: Btn { implicitHeight: px(42); iconSize: px(25) }
}
