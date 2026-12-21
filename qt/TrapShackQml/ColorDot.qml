import QtQuick

/* A colour swatch; ring shows when it's the current colour */
Item {
    id: dot

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: dot.picked(dot.swatch)
    Keys.onReturnPressed: dot.picked(dot.swatch)
    Keys.onEnterPressed: dot.picked(dot.swatch)
    Accessible.role: Accessible.Button
    Accessible.name: dot.name
    Accessible.onPressAction: dot.picked(dot.swatch)
    property color swatch
    property string name: "Color " + swatch
    property real size: 26
    property bool current: Qt.colorEqual(app.color, dot.swatch) && app.usesColor
    signal picked(color c)
    width: size + 6; height: size + 6

    Rectangle {
        anchors.fill: parent; radius: width / 2
        color: "transparent"
        border.color: dot.current ? Qt.rgba(1, 1, 1, 0.85) : "transparent"
        border.width: 1.5
    }
    Rectangle {
        anchors.centerIn: parent
        width: dot.size; height: dot.size; radius: dot.size / 2
        color: dot.swatch
        border.color: Qt.rgba(1, 1, 1, 0.14)
        scale: m.containsMouse ? 1.1 : 1
        Behavior on scale { NumberAnimation { duration: theme.quick; easing.type: Easing.OutCubic } }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: dot.picked(dot.swatch) }
    FocusRing { round: dot.width / 2 }
}
