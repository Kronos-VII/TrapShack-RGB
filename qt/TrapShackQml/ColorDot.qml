import QtQuick

/* A colour swatch; ring shows when it's the current colour */
Item {
    id: dot

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: app.applyColor(dot.swatch)
    Keys.onReturnPressed: app.applyColor(dot.swatch)
    Keys.onEnterPressed: app.applyColor(dot.swatch)
    Accessible.role: Accessible.Button
    Accessible.name: "Colour " + dot.swatch
    Accessible.onPressAction: app.applyColor(dot.swatch)
    property color swatch
    property real size: 26
    readonly property bool current: Qt.colorEqual(app.color, dot.swatch) && app.usesColor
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
        Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyColor(dot.swatch) }
    FocusRing { round: dot.width / 2 }
}
