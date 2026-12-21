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
    implicitHeight: 320

    Flickable {
        id: flick
        anchors.fill: parent; anchors.margins: 1
        contentHeight: all.implicitHeight + 34
        interactive: contentHeight > height + 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: 4; radius: 2; color: theme.thumb }
        }
        ColumnLayout {
            id: all
            x: 19; y: 13; width: flick.width - 38
            spacing: 14
            Heading { text: "Ready-made" }
            GridLayout {
                Layout.fillWidth: true
                columns: root.evenColumns(faces.list.length, faces.columns)
                columnSpacing: theme.gap; rowSpacing: theme.gap
                Repeater {
                    model: faces.list.length
                    ScreenThumb {
                        readonly property var entry: faces.list[index]
                        Layout.fillWidth: true; Layout.preferredWidth: 100; implicitHeight: faces.high
                        desk: faces.desk; title: entry.text
                        source: entry.value !== "" ? faces.desk.faceSource(entry.value) : ""
                        on: entry.value === "" ? faces.desk.tab === "builtin" : faces.desk.tab === "face" && faces.desk.face === entry.value
                        onClicked: faces.desk.look(entry.value === "" ? "builtin" : "face", entry.value)
                    }
                }
            }
            Heading { Layout.topMargin: 4; text: "Start your own from" }
            GridLayout {
                Layout.fillWidth: true
                columns: root.evenColumns(faces.starts.length, faces.columns)
                columnSpacing: theme.gap; rowSpacing: theme.gap
                Repeater {
                    model: faces.starts.length
                    ScreenThumb {
                        Layout.fillWidth: true; Layout.preferredWidth: 100; implicitHeight: faces.high
                        desk: faces.desk; title: faces.starts[index] || ""; source: faces.desk.faceSource("template-" + index); onClicked: faces.startFrom(index)
                    }
                }
            }
        }
    }
}
