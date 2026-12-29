import QtQuick
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Rounded dropdown in the app style. model: [{ text, value }], with an aside in
   a shade of its own at the end where there is more to say */
ComboBox {
    id: box
    property real menuWidth: Math.max(width, px(218))
    property string icon: ""
    readonly property bool compact: height < px(40)
    property int look: SurfaceArt.Button
    property real iconSize: px(23)
    textRole: "text"
    valueRole: "value"
    implicitHeight: px(46)
    implicitWidth: px(192)
    padding: 0; leftPadding: 0; rightPadding: 0      /* the words keep their own room, the arrow lies over it */
    font.family: theme.body
    font.pixelSize: box.compact ? theme.fontSmall : theme.fontLarge; font.letterSpacing: box.compact ? -0.3 : -0.2

    background: Item {
        Surface { look: box.look; hovered: box.hovered; pressed: box.pressed; edge: box.popup.visible || box.activeFocus ? theme.accent : "transparent" }
    }
    readonly property var current: model && currentIndex >= 0 && model[currentIndex] || null
    contentItem: Text {
        Text { id: extra; anchors.right: parent.right; anchors.rightMargin: px(box.compact ? 30 : 42); anchors.verticalCenter: parent.verticalCenter; text: box.current && box.current.aside || ""; color: box.current && box.current.shade || theme.text; font: box.font }
        leftPadding: box.icon !== "" ? px(box.compact ? 20 : 26) + box.iconSize * 1.35 : box.compact ? px(11) : px(18); rightPadding: px(box.compact ? 28 : 38) + (extra.text !== "" ? extra.implicitWidth + px(14) : 0)
        Icon { visible: box.icon !== ""; x: px(box.compact ? 14 : 20); anchors.verticalCenter: parent.verticalCenter; path: box.icon; size: box.iconSize; stroke: 1.6; color: theme.text }
        text: box.displayText
        color: theme.text
        font: box.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: theme.fontTiny
    }
    indicator: Icon {
        x: box.width - width - (box.compact ? px(6) : px(14)); y: (box.height - height) / 2
        path: icons.chevron; size: px(20); stroke: 2; color: theme.text
        rotation: box.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: theme.move } }
    }
    delegate: ItemDelegate {
        width: box.popup.width - px(10)
        x: px(5)
        height: px(44)
        highlighted: box.highlightedIndex === index
        contentItem: Text {
            text: modelData.text
            color: box.currentIndex === index ? theme.accent : theme.text
            font.family: theme.body; font.pixelSize: theme.fontLarge
            font.weight: box.currentIndex === index ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
            rightPadding: more.text !== "" ? more.implicitWidth + px(12) : 0
            Text { id: more; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: modelData.aside || ""; color: modelData.shade || theme.text; font: parent.font }
        }
        background: Rectangle {
            radius: theme.rSmall
            color: parent.highlighted ? theme.lift : "transparent"
        }
    }
    popup: Popup {
        y: box.height + px(8)
        width: box.menuWidth
        padding: px(5)
        implicitHeight: Math.min(px(486), contentItem.implicitHeight + px(10))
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
