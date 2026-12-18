import QtQuick
import QtQuick.Controls.Basic

/* Rounded dropdown in the app style. model: [{ text, value }] */
ComboBox {
    id: box
    property real menuWidth: Math.max(width, 170)
    textRole: "text"
    valueRole: "value"
    implicitHeight: 36
    implicitWidth: 150
    font.family: theme.body
    font.pixelSize: 13

    background: Rectangle {
        radius: theme.r
        color: box.hovered || box.popup.visible ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(1, 1, 1, 0.05)
        border.color: box.popup.visible ? theme.lineHi : theme.line
    }
    contentItem: Text {
        leftPadding: 12; rightPadding: 30
        text: box.displayText
        color: theme.text
        font: box.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Icon {
        x: box.width - width - 10; y: (box.height - height) / 2
        path: icons.chevron; size: 14; stroke: 2.2; color: theme.text2
        rotation: box.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: 140 } }
    }
    delegate: ItemDelegate {
        width: box.popup.width - 8
        x: 4
        height: 34
        highlighted: box.highlightedIndex === index
        contentItem: Text {
            text: modelData.text
            color: box.currentIndex === index ? theme.accent : theme.text
            font.family: theme.body; font.pixelSize: 13
            font.weight: box.currentIndex === index ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 8
            color: parent.highlighted ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
        }
    }
    popup: Popup {
        y: box.height + 6
        width: box.menuWidth
        padding: 4
        implicitHeight: contentItem.implicitHeight + 8
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: box.popup.visible ? box.delegateModel : null
            currentIndex: box.highlightedIndex
        }
        background: Rectangle {
            radius: theme.r
            color: "#121217"
            border.color: Qt.rgba(1, 1, 1, 0.12)
        }
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 110 } }
    }
}
