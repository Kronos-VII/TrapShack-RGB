import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/* Scrolling page body with the standard margins */
Flickable {
    id: flick
    default property alias content: column.data
    contentWidth: width
    contentHeight: column.implicitHeight + 44
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {
        policy: flick.contentHeight > flick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.18) }
    }
    ColumnLayout {
        id: column
        parent: flick.contentItem
        x: 56; y: 18
        width: flick.width - 112
        spacing: 22
    }
}
