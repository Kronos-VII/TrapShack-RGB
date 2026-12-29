import QtQuick
import QtQuick.Layouts

/* The windows both pages with a screen open: a picture or GIF to put on it, all its settings, the screen
   on its own, a name for a template, and everything about one part */
Item {
    id: sheets
    property var desk
    property var ed
    parent: root
    anchors.fill: parent
    z: 90
    function settings() { all.open() }
    function preview() { alone.open() }
    function save() { name.text = ""; keep.open(); name.forceActiveFocus() }
    function part() { one.open() }

    MediaSheet { desk: sheets.desk; ed: sheets.ed }
    Sheet {
        id: all
        objectName: "screenSettings"
        title: "Display Settings"
        subtitle: sheets.desk.cooler ? sheets.desk.cooler.name : ""
        ScreenSettings { desk: sheets.desk }
    }
    Sheet {
        id: alone
        title: "Preview"
        subtitle: "What the screen shows once you apply it, with your real readings."
        readonly property real k: Math.min(px(1100) / sheets.desk.panelWidth, px(560) / sheets.desk.panelHeight)
        panelWidth: Math.max(px(420), sheets.desk.panelWidth * k + px(62))
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: sheets.desk.panelWidth * alone.k; implicitHeight: sheets.desk.panelHeight * alone.k
            radius: px(8); color: "#000000"; border.color: theme.lineHi
            Image { anchors.fill: parent; anchors.margins: 1; cache: false; smooth: true; mipmap: true; source: alone.visible ? sheets.desk.source : "" }
            Text { visible: sheets.desk.source === ""; anchors.centerIn: parent; text: sheets.desk.screenOnly ? "The screen is off" : "The cooler's own display"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge }
        }
    }
    Sheet {
        id: keep
        readonly property bool there: screens.saved.some(function(t) { return t.title === name.text.trim() })
        title: "Save as Template"
        subtitle: "Keeps this layout under Custom, to start from again. The screen isn't changed."
        function done() {
            if(name.text.trim() === "") return
            if(screens.saveTemplate(name.text, { widgets: sheets.ed.widgets, back: sheets.ed.back, shape: sheets.desk.panelWidth / sheets.desk.panelHeight })) app.toast("Template saved")
            else app.problem("That template couldn't be saved.")
            close()
        }
        Field { id: name; Layout.fillWidth: true; maximumLength: 40; placeholderText: "Name of the template"; Accessible.name: "Name of the template"; onAccepted: keep.done() }
        Text { visible: keep.there; Layout.fillWidth: true; text: "Replaces the template with this name."; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: keep.close() }
            Btn { text: keep.there ? "Replace" : "Save"; variant: "primary"; enabled: name.text.trim() !== ""; onClicked: keep.done() }
        }
    }
    Sheet {
        id: one
        title: sheets.ed.one ? sheets.ed.nameOf(sheets.ed.one) : ""
        panelWidth: px(420)
        WidgetForm { desk: sheets.desk; ed: sheets.ed; Layout.fillWidth: true; open: "place" }
    }
}
