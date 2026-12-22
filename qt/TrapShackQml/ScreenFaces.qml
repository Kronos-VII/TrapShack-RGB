import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

/* Templates for a display: ready-made layouts, then starting points for one
   of your own */
Card {
    id: faces
    property var desk
    property var list: []                   /* { text, value }; no value: switched off */
    readonly property var starts: desk.cooler ? screens.templates(desk.key).map(function(t) { return t.title }) : []
    readonly property int columns: Math.max(1, Math.floor((width - 24) / 250))
    readonly property real high: ((width - 40 - (columns - 1) * 14) / columns - 10) * desk.panelHeight / desk.panelWidth + 46
    signal startFrom(int index)
    implicitHeight: px(410)

    Flickable {
        id: flick
        anchors.fill: parent; anchors.margins: 1
        contentHeight: all.implicitHeight + px(44)
        interactive: contentHeight > height + 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: px(5); radius: 2; color: theme.thumb }
        }
        ColumnLayout {
            id: all
            x: px(24); y: px(17); width: flick.width - px(49)
            spacing: px(18)
            Heading { text: "Ready-made" }
            GridLayout {
                Layout.fillWidth: true
                columns: root.evenColumns(faces.list.length, faces.columns)
                columnSpacing: theme.gap; rowSpacing: theme.gap
                Repeater {
                    model: faces.list.length
                    ScreenThumb {
                        readonly property var entry: faces.list[index]
                        Layout.fillWidth: true; Layout.preferredWidth: px(128); implicitHeight: faces.high
                        desk: faces.desk; title: entry.text
                        source: entry.value !== "" ? faces.desk.faceSource(entry.value) : ""
                        on: entry.value === "" ? faces.desk.tab === "builtin" : faces.desk.tab === "face" && faces.desk.face === entry.value
                        onClicked: faces.desk.look(entry.value === "" ? "builtin" : "face", entry.value)
                    }
                }
            }
            Heading { Layout.topMargin: px(5); text: "Start your own from" }
            GridLayout {
                Layout.fillWidth: true
                columns: root.evenColumns(faces.starts.length, faces.columns)
                columnSpacing: theme.gap; rowSpacing: theme.gap
                Repeater {
                    model: faces.starts.length
                    ScreenThumb {
                        Layout.fillWidth: true; Layout.preferredWidth: px(128); implicitHeight: faces.high
                        desk: faces.desk; title: faces.starts[index] || ""; source: faces.desk.faceSource("template-" + index); onClicked: faces.startFrom(index)
                    }
                }
            }
        }
    }
}
