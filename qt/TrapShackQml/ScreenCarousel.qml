import QtQuick
import QtQuick.Layouts

/* Ready-made layouts in a row, the arrows bringing up the rest. A click
   looks at one; the screen gets it when it is applied */
RowLayout {
    id: row
    property var desk
    property var faces: []                  /* { text, value }; no value: the screen's own display */
    property real tall: px(172)
    Layout.fillWidth: true
    spacing: px(13)
    Arrow { icon: icons.left; tip: "Back"; enabled: strip.contentX > 1; onClicked: strip.slide(-1) }
    ListView {
        id: strip
        readonly property int fit: Math.max(2, Math.floor((width + spacing) / (160 * row.tall / 134)))
        readonly property real each: (width - spacing * (Math.min(fit, count) - 1)) / Math.max(1, Math.min(fit, count))
        function slide(way) { contentX = Math.max(0, Math.min(contentWidth - width, contentX + way * (each + spacing))) }
        Layout.fillWidth: true; implicitHeight: row.tall
        orientation: ListView.Horizontal; clip: true; spacing: px(15)
        boundsBehavior: Flickable.StopAtBounds
        model: row.faces.length
        Behavior on contentX { enabled: !strip.moving; NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
        delegate: ScreenThumb {
            readonly property var entry: row.faces[index] || ({ text: "", value: "" })
            width: strip.each; height: row.tall
            desk: row.desk; title: entry.text
            readonly property bool bare: entry.value === "custom" && row.desk.cooler !== null && (row.desk.cooler.layout ? row.desk.cooler.layout.widgets || [] : []).length === 0
            source: entry.value !== "" && !bare ? row.desk.faceSource(entry.value) : ""
            icon: bare ? icons.picture : icons.cooler
            on: entry.value === "" ? row.desk.tab === "builtin" : row.desk.tab === "face" && row.desk.face === entry.value
            onClicked: row.desk.look(entry.value === "" ? "builtin" : "face", entry.value)
        }
    }
    Arrow { icon: icons.right; tip: "More"; enabled: strip.contentX < strip.contentWidth - strip.width - 1; onClicked: strip.slide(1) }
}
