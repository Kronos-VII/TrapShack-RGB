import QtQuick

/* A colour to pick; the one in use has a white line round it */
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
    property bool current: Qt.colorEqual(app.color, dot.swatch) && app.usesColor
    signal picked(color c)
    implicitWidth: px(37); implicitHeight: px(34)

    Rectangle {
        anchors.centerIn: parent
        width: px(33); height: px(31); radius: px(6)
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.lighter(dot.swatch, 1.12) }
            GradientStop { position: 1; color: Qt.darker(dot.swatch, 1.10) }
        }
        border.color: dot.current ? "#FFFFFF" : Qt.rgba(1, 1, 1, m.containsMouse ? 0.6 : 0.16)
        border.width: dot.current ? Math.max(1, px(2)) : 1
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: dot.picked(dot.swatch) }
    FocusRing { round: theme.rSmall }
}
