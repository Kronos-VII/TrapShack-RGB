import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/* Scrolling page body with the standard margins */
Flickable {
    id: flick
    default property alias content: column.data
    contentWidth: width
    contentHeight: column.y + column.implicitHeight + root.dockInset
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {
        bottomPadding: root.dockInset
        policy: flick.contentHeight > flick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.18) }
    }
    ColumnLayout {
        id: column
        parent: flick.contentItem
        /* Narrower margins in small windows */
        readonly property real margin: flick.width < 1000 ? 28 : 56
        width: Math.min(flick.width - margin * 2, root.pageMax)
        x: (flick.width - width) / 2; y: 18
        spacing: 22
    }
}
