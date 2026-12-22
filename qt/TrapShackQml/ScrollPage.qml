import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/* Scrolling page body with the standard margins. fits is true when the
   page is shown whole, so a page can let its panels fill the height */
Flickable {
    id: flick
    default property alias content: column.data
    property real spacing: theme.gap
    readonly property real room: height - root.pageFoot - 8
    contentWidth: width
    contentHeight: column.implicitHeight + root.pageFoot + 8
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentHeight > height + 1
    ScrollBar.vertical: ScrollBar {
        bottomPadding: root.pageFoot
        policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        contentItem: Rectangle { implicitWidth: 4; radius: 2; color: theme.thumb }
    }
    ColumnLayout {
        id: column
        parent: flick.contentItem
        width: Math.min(flick.width - root.pageMargin * 2, root.pageMax)
        x: (flick.width - width) / 2; y: 8
        spacing: flick.spacing
    }
}
