import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/* Scrolling page body with the standard margins. fits is true when the
   page is shown whole, so a page can let its panels fill the height */
Flickable {
    id: flick
    default property alias content: column.data
    property real spacing: theme.gap
    readonly property real room: height - root.pageFoot - column.y
    contentWidth: width
    contentHeight: column.implicitHeight + root.pageFoot + column.y
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentHeight > height + 1
    ScrollBar.vertical: ScrollBar {
        bottomPadding: root.pageFoot
        policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        contentItem: Rectangle { implicitWidth: px(5); radius: 2; color: theme.thumb }
    }
    ColumnLayout {
        id: column
        parent: flick.contentItem
        width: Math.min(flick.width - root.pageMargin * 2, root.pageMax)
        x: (flick.width - width) / 2; y: px(root.page === "home" ? 18 : 13)
        spacing: flick.spacing
    }
}
