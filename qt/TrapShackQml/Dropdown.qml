import QtQuick
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Rounded dropdown in the app style. model: [{ text, value }] */
ComboBox {
    id: box
    property real menuWidth: Math.max(width, 170)
    property string icon: ""
    textRole: "text"
    valueRole: "value"
    implicitHeight: 36
    implicitWidth: 150
    font.family: theme.body
    font.pixelSize: 14

    background: Item {
        Surface { look: SurfaceArt.Button; hovered: box.hovered; pressed: box.pressed; edge: box.popup.visible || box.activeFocus ? theme.accent : "transparent" }
    }
    contentItem: Text {
        leftPadding: box.icon !== "" ? 36 : 12; rightPadding: 30
        Icon { visible: box.icon !== ""; x: 11; anchors.verticalCenter: parent.verticalCenter; path: box.icon; size: 18; stroke: 1.6; color: theme.text }
        text: box.displayText
        color: theme.text
        font: box.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Icon {
        x: box.width - width - 10; y: (box.height - height) / 2
        path: icons.chevron; size: 16; stroke: 2; color: theme.text
        rotation: box.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: theme.move } }
    }
    delegate: ItemDelegate {
        width: box.popup.width - 8
        x: 4
        height: 34
        highlighted: box.highlightedIndex === index
        contentItem: Text {
            text: modelData.text
            color: box.currentIndex === index ? theme.accent : theme.text
            font.family: theme.body; font.pixelSize: 14
            font.weight: box.currentIndex === index ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
        }
        background: Rectangle {
            radius: theme.rSmall
            color: parent.highlighted ? theme.lift : "transparent"
        }
    }
    popup: Popup {
        y: box.height + 6
        width: box.menuWidth
        padding: 4
        implicitHeight: Math.min(380, contentItem.implicitHeight + 8)
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: box.popup.visible ? box.delegateModel : null
            currentIndex: box.highlightedIndex
        }
        background: Rectangle {
            radius: theme.r
            color: theme.bg2
            border.color: theme.lineHi
        }
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.move; easing.type: Easing.OutCubic } }
    }
}
