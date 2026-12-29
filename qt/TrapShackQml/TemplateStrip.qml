import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Layouts to look at and start from, in groups. A click shows one in the
   preview; the screen gets it when it is applied */
Card {
    id: strip
    property var desk
    property var ed
    property bool below: false              /* the groups in a row of their own, under the title, and two rows of layouts */
    property bool dots: false
    property string group: "all"
    readonly property var groups: [ { text: "All", value: "all" }, { text: "System", value: "system" }, { text: "Performance", value: "performance" }, { text: "Minimal", value: "minimal" }, { text: "Custom", value: "custom" } ].slice(below ? 1 : 0)

    /* The same kind of screen: a layout for a long bar is no use on a square one */
    readonly property real shape: desk.panelWidth / desk.panelHeight
    readonly property var entries: {
        if(!desk.hasScreen) return []
        var list = [], ready = screens.faces.filter(function(f) { return f.id !== "custom" && (f.id !== "cooler" || screens.cooling) })
                                .map(function(f) { return { title: f.title, group: f.group, face: f.id, show: f.id } })
        if(!desk.screenOnly) list = ready
        screens.templates(desk.key).forEach(function(t, i) { list.push({ title: t.title, group: t.group, layout: t, show: "template-" + i }) })
        if(desk.screenOnly) list = list.concat(ready)
        list.push({ title: "My layout", group: "custom", face: "custom", show: "custom" })
        screens.saved.forEach(function(t, i) { if(kindOf(t.shape || 1) === kindOf(strip.shape)) list.push({ title: t.title, group: "custom", layout: t, show: "saved-" + i, saved: i }) })
        list.push({ title: "Open a design from a file", group: "custom", file: true, show: "" })
        list.push({ title: desk.screenOnly ? "Off" : "The cooler's own", group: "custom", face: "", show: "" })
        return list
    }
    function kindOf(ratio) { return ratio > 2 ? 2 : ratio < 0.5 ? 0 : 1 }
    readonly property var shown: group === "all" ? entries : entries.filter(function(e) { return e.group === strip.group })
    property string from: ""                /* the template the layout was started from, until it is changed */
    Connections { target: strip.ed; function onMineChanged() { strip.from = "" } }
    function take(entry) {
        if(entry.file) {
            var added = screens.openTemplate()
            if(added.title) app.toast(kindOf(added.shape) === kindOf(shape) ? "\u201c" + added.title + "\u201d is in Custom now" : "\u201c" + added.title + "\u201d is for a screen of another shape, and waits there")
            return
        }
        if(entry.layout) { ed.startFrom(entry.layout); from = entry.show }
        else { ed.remember(); desk.look(entry.face === "" ? "builtin" : "face", entry.face); ed.chosen = -1 }
    }
    function lit(entry) {
        if(entry.file) return false
        if(entry.layout) return ed.own && from === entry.show
        return entry.face === "" ? desk.tab === "builtin" : desk.tab === "face" && desk.face === entry.face && !(entry.face === "custom" && from !== "")
    }

    PanelHead {
        id: head
        text: strip.below ? "Templates" : "Display Templates"; icon: strip.below ? icons.layers : icons.picture
        line: true
        Repeater { model: strip.below ? 0 : strip.groups.length; Chip_ { entry: strip.groups[index] } }
    }
    RowLayout {
        id: row
        visible: strip.below
        x: px(60); y: head.height + px(4); width: parent.width - px(108)
        spacing: px(12)
        Repeater { model: strip.below ? strip.groups.length : 0; Chip_ { entry: strip.groups[index]; Layout.fillWidth: true } }
    }

    Arrow { id: back; x: px(12); anchors.verticalCenter: list.verticalCenter; implicitWidth: px(34); icon: icons.left; tip: "Back"; enabled: list.contentX > 1; onClicked: list.slide(-1) }
    GridView {
        id: list
        readonly property int  lines: strip.below ? 2 : 1
        readonly property real gap: px(14)
        readonly property real glass: cellHeight - (lines > 1 ? px(10) : 0) - px(4)
        readonly property real wide: Math.max(px(64), Math.min(px(240), glass * strip.shape))
        readonly property int fit: Math.max(1, Math.floor(width / (wide + gap)))      /* only whole ones show */
        readonly property int pages: Math.max(1, Math.ceil((contentWidth - 1) / Math.max(1, width)))
        readonly property int page: atXEnd ? pages - 1 : Math.round(contentX / Math.max(1, width))
        function slide(way) { toPage(Math.max(0, Math.min(pages - 1, page + way))) }
        function toPage(n) { contentX = Math.max(0, Math.min(contentWidth - width, n * fit * cellWidth)) }
        anchors.left: back.right; anchors.right: next.left; anchors.leftMargin: px(6); anchors.rightMargin: px(6)
        y: (strip.below ? row.y + row.height + px(11) : head.height + px(8)); height: parent.height - y - (strip.dots ? px(25) : px(12))
        flow: GridView.FlowTopToBottom; clip: true
        cellHeight: Math.floor(height / lines); cellWidth: count > fit * lines ? width / fit : wide + gap
        boundsBehavior: Flickable.StopAtBounds
        Behavior on contentX { enabled: !list.moving; NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
        model: strip.shown.length
        delegate: Item {
            width: list.cellWidth; height: list.cellHeight
            Item {
                id: tile
                readonly property var entry: strip.shown[index] || ({ title: "", show: "" })
                readonly property bool on: strip.lit(entry)
                anchors.centerIn: parent; width: list.wide; height: list.glass + px(4)
                Rectangle { x: px(2); y: px(2); width: parent.width - px(4); height: parent.height - px(4); radius: px(6); color: "#050506"
                    Image {
                        anchors.fill: parent; anchors.margins: px(2)
                        fillMode: Image.PreserveAspectFit; cache: false; smooth: true; mipmap: true
                        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), 0)
                        /* On a page nobody has open it stays as it was */
                        Binding on source { when: strip.visible; restoreMode: Binding.RestoreNone; value: tile.entry.show !== "" ? strip.desk.faceSource(tile.entry.show) : "" }
                    }
                    Icon { visible: tile.entry.show === ""; anchors.centerIn: parent; path: tile.entry.file ? icons.folder : strip.desk.screenOnly ? icons.power : icons.cooler; size: px(32); stroke: 1.4; color: theme.text }
                }
                Surface { look: SurfaceArt.Frame; radius: px(7); edge: tile.on ? theme.bright : tm.containsMouse ? theme.lineHi : "transparent" }
                Rectangle { visible: tile.on; anchors.fill: parent; radius: px(7); color: "transparent"; border.color: theme.bright; border.width: Math.max(1, px(2)) }
                Clickable { id: tm; name: tile.entry.title; round: px(7); anchors.fill: parent; onClicked: strip.take(tile.entry) }
                Tip { visible: tm.containsMouse; text: tile.entry.title }
                HoverHandler { id: at }
                Row {
                    visible: tile.entry.saved !== undefined
                    opacity: at.hovered || tm.activeFocus || share.activeFocus || drop.activeFocus ? 1 : 0
                    anchors.right: parent.right; anchors.top: parent.top; anchors.margins: px(4)
                    spacing: px(4)
                    Btn { id: share; implicitWidth: px(28); implicitHeight: px(28); icon: icons.share; tip: "Save as a file to share"; onClicked: screens.shareTemplate(tile.entry.saved) }
                    Btn { id: drop; implicitWidth: px(28); implicitHeight: px(28); icon: icons.close; tip: "Delete this template"; onClicked: { gone.entry = tile.entry; gone.open() } }
                }
            }
        }
    }
    Arrow { id: next; anchors.right: parent.right; anchors.rightMargin: px(12); anchors.verticalCenter: list.verticalCenter; implicitWidth: px(34); icon: icons.right; tip: "More"; enabled: !list.atXEnd; onClicked: list.slide(1) }

    Row {
        visible: strip.dots && list.pages > 1
        anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: px(6)
        spacing: px(12)
        Repeater {
            model: list.pages
            Rectangle {
                width: px(11); height: width; radius: width / 2
                color: list.page === index ? theme.bright : "#58585C"
                Clickable { name: "Page " + (index + 1); round: parent.radius; anchors.fill: parent; onClicked: list.toPage(index) }
            }
        }
    }

    Sheet {
        id: gone
        parent: root
        property var entry: ({ title: "" })
        title: "Delete this template?"
        subtitle: entry.title + " goes for good. The screen stays as it is."
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: gone.close() }
            Btn { text: "Delete"; variant: "danger"; onClicked: { screens.removeTemplate(gone.entry.saved); gone.close() } }
        }
    }

    component Chip_: Choice {
        property var entry
        size: theme.fontSmall; implicitHeight: px(30); implicitWidth: Math.max(px(78), base + px(26))
        text: entry.text; on: strip.group === entry.value
        onClicked: { strip.group = entry.value; list.contentX = 0 }
    }
}
