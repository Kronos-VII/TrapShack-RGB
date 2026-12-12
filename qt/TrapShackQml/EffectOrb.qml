import QtQuick

/* One effect as a glowing orb with its name underneath, the same
   everywhere in the app. A white ring marks the one that's playing */
Item {
    id: orb

    /* Keyboard: Tab reaches it, Space or Enter presses it */
    activeFocusOnTab: visible && enabled
    Keys.onSpacePressed: orb.clicked()
    Keys.onReturnPressed: orb.clicked()
    Keys.onEnterPressed: orb.clicked()
    Accessible.role: Accessible.Button
    Accessible.name: orb.label
    Accessible.onPressAction: orb.clicked()
    property int    effect: 0
    property color  tint: app.usesColor ? app.color : theme.accent
    property string label: ""
    property real   size: 74
    property bool   active: app.effect === effect
    readonly property bool hot: mouse.containsMouse
    signal clicked()

    implicitWidth: size + 12
    implicitHeight: size + 8 + 30

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 0
        width: orb.size + 6; height: width; radius: width / 2
        color: "transparent"
        border.color: orb.active ? Qt.rgba(1, 1, 1, 0.85) : (orb.hot ? theme.lineHi : "transparent")
        border.width: 1.5
        Behavior on border.color { ColorAnimation { duration: 160 } }
    }
    EffectFrame {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 3
        width: orb.size; height: width; radius: width / 2
        effect: orb.effect
        color: orb.tint
        brightness: 100; speed: 50
        glow: true
        animate: orb.active || orb.hot
        scale: orb.hot ? 1.05 : 1
        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: orb.size + 16
        width: parent.width + 8
        horizontalAlignment: Text.AlignHCenter
        text: orb.label
        elide: Text.ElideRight
        color: orb.active || orb.hot ? theme.text : theme.text2
        font.family: theme.body; font.pixelSize: 12; font.weight: orb.active ? Font.DemiBold : Font.Medium
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: orb.clicked() }
    FocusRing { round: orb.width / 2 }
}
