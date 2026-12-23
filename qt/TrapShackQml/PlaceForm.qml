import QtQuick
import QtQuick.Layouts

/* How the picture or GIF that was just picked lies on the screen. It is
   sent from the foot of the page */
ColumnLayout {
    id: form
    property var desk
    readonly property var pick: desk.pick || ({ name: "", detail: "", gif: false, behind: false })
    spacing: px(6)
    RowLayout {
        Layout.fillWidth: true
        spacing: px(12)
        Text { Layout.fillWidth: true; Layout.minimumWidth: px(60); text: form.pick.name; elide: Text.ElideMiddle; color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
        Segmented {
            small: true; implicitHeight: px(35)
            options: [ { text: "Behind my layout", value: true }, { text: "On its own", value: false } ]
            current: form.pick.behind
            onPicked: (v) => form.desk.pickAgain(v)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: px(12)
        Segmented {
            small: true; implicitHeight: px(35)
            options: [ { text: "Fill", value: "cover" }, { text: "Show it all", value: "contain" }, { text: "Blurred sides", value: "blur" } ]
            current: form.desk.fit
            onPicked: (v) => { form.desk.fit = v; form.desk.zoom = 1; screens.setFit(form.desk.key, v) }
        }
        Text { text: "Zoom"; color: theme.text; font.family: theme.body; font.pixelSize: px(17) }
        AccentSlider {
            id: zoom
            Layout.fillWidth: true
            from: 1; to: 4; stepSize: 0
            Accessible.name: "Zoom"
            onMoved: { form.desk.zoom = value; screens.setZoom(form.desk.key, value) }
            Binding on value { when: !zoom.pressed; value: form.desk.zoom }
        }
    }
}
