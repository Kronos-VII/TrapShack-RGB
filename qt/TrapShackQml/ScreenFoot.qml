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
    FootBtn { text: "Reset"; icon: icons.undo; implicitWidth: px(130); tip: "Back to what is on the screen now"; enabled: foot.desk.waiting || foot.desk.pick !== null || foot.ed.past.length > 0; onClicked: { if(foot.desk.pick) foot.desk.dropPick(); else foot.ed.reset() } }
    FootBtn { text: "Preview"; icon: icons.eye; implicitWidth: px(152); onClicked: foot.preview() }
    Text { Layout.fillWidth: true; Layout.minimumWidth: 0; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: foot.desk.news; color: theme.text2; font.family: theme.body; font.pixelSize: px(16) }
    FootBtn { text: "Save as Template"; icon: icons.layers; implicitWidth: px(205); enabled: foot.desk.tab === "face" && !foot.desk.pick; onClicked: foot.save() }
    FootBtn { text: "Apply to AIO"; icon: icons.check; variant: "primary"; implicitWidth: px(204); enabled: foot.desk.sendable; onClicked: foot.desk.apply() }
    component FootBtn: Btn { implicitHeight: px(42); iconSize: px(25) }
}
