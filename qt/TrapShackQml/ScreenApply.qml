import QtQuick
import QtQuick.Layouts

/* What you see is only a preview until this puts it on the screen */
RowLayout {
    id: apply
    property var desk
    Layout.fillWidth: true
    spacing: px(13)
    Text {
        Layout.fillWidth: true; elide: Text.ElideRight
        text: screens.preparing >= 0 ? "Making your GIF fit the screen… " + screens.preparing + " %"
            : apply.desk.blocked !== "" ? apply.desk.blocked
            : apply.desk.waiting ? "Only a preview until you apply it." : "This is on the screen now."
        color: theme.text2; font.family: theme.body; font.pixelSize: px(16)
    }
    Btn { visible: apply.desk.waiting && apply.desk.face !== "custom"; text: "Cancel"; variant: "ghost"; onClicked: apply.desk.settled() }
    Btn {
        text: apply.desk.tab === "builtin" && apply.desk.screenOnly ? "Switch the screen off" : apply.desk.screenOnly ? "Apply to display" : "Apply to AIO"
        variant: "primary"
        implicitWidth: px(215); implicitHeight: px(49)
        enabled: apply.desk.waiting && apply.desk.screenUsable
        onClicked: apply.desk.show()
    }
}
