import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* The one place for what fills a screen: GIFs and pictures you used before,
   and the app's own backgrounds. The first tile brings in a new one */
Card {
    id: strip
    property var desk
    property var ed
    property bool below: false              /* the groups in a row of their own, and two rows of pictures */
    property string group: "images"
    readonly property var groups: [ { text: "GIFs", value: "gifs" }, { text: "Pictures", value: "custom" }, { text: "Backgrounds", value: "images" } ]
    readonly property var entries: group === "images" ? screens.backgrounds.map(function(b) { return { title: b.text, back: b.value } })
        : screens.recent.filter(function(r) { return r.gif === (strip.group === "gifs") }).map(function(r) { return { title: r.name, path: r.path, url: r.url } })
    readonly property string adds: group === "gifs" ? "Add GIF" : "Add Picture"
    function browse() { desk.pickFile(screens.browse(group === "gifs" ? "gif" : "picture")) }

    PanelHead {
        id: head
        text: "Pictures & GIFs"; icon: icons.gif
        Repeater { model: strip.below ? 0 : strip.groups.length; Chip_ { entry: strip.groups[index]; implicitWidth: px(112) } }
    }
    RowLayout {
        id: row
        visible: strip.below
        x: px(48); y: head.height + px(4); width: parent.width - px(96)
        spacing: px(12)
        Repeater { model: strip.below ? strip.groups.length : 0; Chip_ { entry: strip.groups[index]; Layout.fillWidth: true } }
    }

    Arrow { id: back; x: px(8); anchors.verticalCenter: list.verticalCenter; implicitWidth: px(34); icon: icons.left; tip: "Back"; enabled: list.contentX > 1; onClicked: list.slide(-1) }
    Item {
        id: fresh
        x: back.x + back.width + px(8); y: list.y; width: px(104); height: list.height
        Surface { look: SurfaceArt.TileOn; hovered: nm.containsMouse }
        Column {
            anchors.centerIn: parent
            spacing: px(4)
            Icon { anchors.horizontalCenter: parent.horizontalCenter; path: icons.plus; size: px(28); stroke: 1.8; color: theme.text }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: strip.adds; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; font.weight: Font.DemiBold }
        }
        Clickable { id: nm; name: strip.adds; round: theme.rTile; anchors.fill: parent; onClicked: strip.browse() }
        Tip { visible: nm.containsMouse; text: "From your PC, of any size" }
    }
    GridView {
        id: list
        readonly property int  lines: strip.below ? 2 : 1
        readonly property real gap: px(11)
        /* Only whole ones show */
        readonly property int fit: Math.max(1, Math.floor(width / px(103)))
        function slide(way) { contentX = Math.max(0, Math.min(contentWidth - width, contentX + way * fit * cellWidth)) }
        anchors.left: fresh.right; anchors.right: next.left; anchors.leftMargin: px(12); anchors.rightMargin: px(6)
        y: strip.below ? row.y + row.height + px(11) : head.height + px(11); height: parent.height - y - px(14)
        flow: GridView.FlowTopToBottom; clip: true
        cellWidth: width / fit; cellHeight: Math.floor(height / lines)
        boundsBehavior: Flickable.StopAtBounds
        Behavior on contentX { enabled: !list.moving; NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
        model: strip.entries.length
        delegate: Item {
            width: list.cellWidth; height: list.cellHeight
            Item {
                id: tile
                readonly property var entry: strip.entries[index] || ({ title: "" })
                readonly property bool on: entry.back !== undefined && strip.desk.tab === "face" && !strip.ed.behind && strip.ed.back === entry.back
                anchors.centerIn: parent; width: parent.width - list.gap; height: parent.height - (list.lines > 1 ? px(8) : 0)
                Rectangle { anchors.fill: parent; anchors.margins: 1; radius: px(6); color: "#050506" }
                Image {
                    anchors.fill: parent; anchors.margins: px(2)
                    fillMode: Image.PreserveAspectCrop; smooth: true; mipmap: true; asynchronous: tile.entry.url !== undefined
                    sourceSize: tile.entry.url !== undefined ? Qt.size(320, 0) : Qt.size(0, Math.ceil(height * Screen.devicePixelRatio))
                    source: tile.entry.back !== undefined ? strip.desk.key === "" ? "" : "image://screens/back/" + tile.entry.back + "/" + strip.desk.key + "/" + String(app.accent).substring(1) : tile.entry.url || ""
                }
                Rectangle { anchors.fill: parent; radius: px(6); color: "transparent"; border.color: tile.on ? theme.bright : mm.containsMouse ? "#8A8A90" : "#4A4A4E"; border.width: tile.on ? Math.max(1, px(2)) : 1 }
                Clickable { id: mm; name: tile.entry.title; round: px(6); anchors.fill: parent; onClicked: tile.entry.back !== undefined ? strip.ed.setBack(tile.entry.back) : strip.desk.pickFile(tile.entry.path) }
                Tip { visible: mm.containsMouse; text: tile.entry.title }
                Btn {
                    visible: tile.entry.path !== undefined && (mm.containsMouse || hovered)
                    anchors.right: parent.right; anchors.top: parent.top; anchors.margins: px(3)
                    implicitWidth: px(26); implicitHeight: px(26)
                    icon: icons.close; tip: "Take it off this list. The file stays"
                    onClicked: screens.forgetRecent(tile.entry.path)
                }
            }
        }
    }
    Text {
        visible: strip.entries.length === 0
        anchors.left: list.left; anchors.right: list.right; anchors.verticalCenter: list.verticalCenter
        text: strip.group === "gifs" ? "Add a GIF from your PC. It stays here, to use again with one click." : "Add a picture from your PC. It stays here, to use again with one click."
        wrapMode: Text.WordWrap; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall
    }
    Arrow { id: next; anchors.right: parent.right; anchors.rightMargin: px(8); anchors.verticalCenter: list.verticalCenter; implicitWidth: px(34); icon: icons.right; tip: "More"; enabled: !list.atXEnd; onClicked: list.slide(1) }

    component Chip_: Choice {
        property var entry
        size: theme.fontSmall; implicitHeight: px(30)
        text: entry.text; on: strip.group === entry.value
        onClicked: { strip.group = entry.value; list.contentX = 0 }
    }
}
