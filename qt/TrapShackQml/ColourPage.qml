import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

ScrollPage {
    id: page

    /* Picker state in HSV; follows the lights unless you're dragging */
    property real h: 0
    property real s: 1
    property real v: 1
    property bool dragging: false

    function syncFromApp() {
        if(dragging) return
        var c = app.color
        if(c.hsvHue >= 0) h = c.hsvHue
        s = c.hsvSaturation
        v = c.hsvValue
        hexField.text = c.toString().toUpperCase()
    }
    function pick() {
        var c = app.hsv(h, s, v)
        hexField.text = c.toString().toUpperCase()
        app.pickColor(c)
    }

    Connections { target: app; function onLookChanged() { page.syncFromApp() } }
    Component.onCompleted: syncFromApp()

    PageHeader {
        title: "Colour"
        subtitle: "One colour for every device. It comes back on its own every time your PC starts."
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 16

        /* Picker */
        Card {
            Layout.preferredWidth: 420
            implicitHeight: 452
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 16

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Rectangle {
                        id: area
                        anchors.fill: parent
                        radius: 14
                        color: app.hsv(page.h, 1, 1)
                        Rectangle {
                            anchors.fill: parent; radius: 14
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0; color: "#FFFFFFFF" }
                                GradientStop { position: 1; color: "#00FFFFFF" }
                            }
                        }
                        Rectangle {
                            anchors.fill: parent; radius: 14
                            gradient: Gradient {
                                GradientStop { position: 0; color: "#00000000" }
                                GradientStop { position: 1; color: "#FF000000" }
                            }
                        }
                        Rectangle { anchors.fill: parent; radius: 14; color: "transparent"; border.color: theme.line }
                    }
                    Rectangle {
                        width: 20; height: 20; radius: 10
                        x: page.s * area.width - width / 2
                        y: (1 - page.v) * area.height - height / 2
                        color: app.hsv(page.h, page.s, page.v)
                        border.color: "#FFFFFF"; border.width: 3
                        Rectangle { anchors.fill: parent; anchors.margins: -1; radius: width / 2; color: "transparent"; border.color: Qt.rgba(0, 0, 0, 0.35) }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.CrossCursor
                        function at(mx, my) {
                            page.s = Math.max(0, Math.min(1, mx / width))
                            page.v = Math.max(0, Math.min(1, 1 - my / height))
                            page.pick()
                        }
                        onPressed: (m) => { page.dragging = true; at(m.x, m.y) }
                        onPositionChanged: (m) => { if(pressed) at(m.x, m.y) }
                        onReleased: { page.dragging = false }
                    }
                }

                /* Hue */
                Item {
                    Layout.fillWidth: true
                    implicitHeight: 18
                    Rectangle {
                        id: hueBar
                        anchors.fill: parent; anchors.topMargin: 3; anchors.bottomMargin: 3
                        radius: 6
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.000; color: "#FF0000" }
                            GradientStop { position: 0.167; color: "#FFFF00" }
                            GradientStop { position: 0.333; color: "#00FF00" }
                            GradientStop { position: 0.500; color: "#00FFFF" }
                            GradientStop { position: 0.667; color: "#0000FF" }
                            GradientStop { position: 0.833; color: "#FF00FF" }
                            GradientStop { position: 1.000; color: "#FF0000" }
                        }
                    }
                    Rectangle {
                        width: 18; height: 18; radius: 9
                        x: page.h * parent.width - width / 2
                        color: app.hsv(page.h, 1, 1)
                        border.color: "#FFFFFF"; border.width: 3
                    }
                    MouseArea {
                        anchors.fill: parent; anchors.margins: -6
                        cursorShape: Qt.PointingHandCursor
                        function at(mx) {
                            page.h = Math.max(0, Math.min(0.999, (mx - 6) / (width - 12)))
                            if(page.s < 0.05) page.s = 1
                            if(page.v < 0.05) page.v = 1
                            page.pick()
                        }
                        onPressed: (m) => { page.dragging = true; at(m.x) }
                        onPositionChanged: (m) => { if(pressed) at(m.x) }
                        onReleased: { page.dragging = false }
                    }
                }
            }
        }

        /* Current colour, swatches, brightness */
        Card {
            Layout.fillWidth: true
            implicitHeight: 452
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 22
                spacing: 18

                RowLayout {
                    spacing: 16
                    Rectangle {
                        width: 64; height: 64; radius: 18
                        color: app.usesColor ? app.color : app.hsv(page.h, page.s, page.v)
                        border.color: Qt.rgba(1, 1, 1, 0.16)
                        Rectangle {
                            anchors.fill: parent; radius: 18
                            gradient: Gradient {
                                GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.22) }
                                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0) }
                            }
                        }
                    }
                    ColumnLayout {
                        spacing: 6
                        Text { text: "Current colour"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
                        TextField {
                            id: hexField
                            implicitWidth: 140; implicitHeight: 36
                            color: theme.text
                            font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold
                            font.capitalization: Font.AllUppercase
                            leftPadding: 12
                            selectByMouse: true
                            maximumLength: 7
                            validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
                            background: Rectangle {
                                radius: 10
                                color: Qt.rgba(1, 1, 1, 0.05)
                                border.color: hexField.activeFocus ? theme.tint(0.6) : theme.line
                            }
                            onEditingFinished: {
                                var t = text.replace("#", "")
                                if(t.length === 6) app.applyColor("#" + t)
                                else page.syncFromApp()
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: theme.line }

                ColumnLayout {
                    spacing: 10
                    Text { text: "QUICK PICKS"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.6 }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater { model: app.quickColors; ColorDot { swatch: modelData.color; size: 30 } }
                    }
                }

                ColumnLayout {
                    visible: app.recentColors.length > 0
                    spacing: 10
                    Text { text: "RECENT"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.6 }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater { model: app.recentColors; ColorDot { swatch: modelData; size: 26 } }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { text: "TRY IT WITH"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 1.6 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Repeater {
                            model: app.effects.filter(function(e) { return !e.scene }).slice(0, 5)
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                spacing: 6
                                readonly property bool active: app.effect === modelData.id
                                EffectFrame {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 46
                                    radius: 11
                                    effect: modelData.id
                                    color: app.hsv(page.h, page.s, page.v)
                                    brightness: 100; speed: 50
                                    animate: tryMouse.containsMouse || parent.active
                                    border.width: 0
                                    Rectangle { anchors.fill: parent; radius: 11; color: "transparent"; border.color: parent.parent.active ? theme.tint(0.8) : "transparent"; border.width: 1.5 }
                                    MouseArea { id: tryMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.applyEffect(modelData.id) }
                                }
                                Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: modelData.name; color: parent.active ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: parent.active ? Font.DemiBold : Font.Normal; elide: Text.ElideRight }
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout { Layout.fillWidth: true
                        Text { text: "Brightness"; color: theme.text2; font.family: theme.body; font.pixelSize: 13; Layout.fillWidth: true }
                        Text { text: app.brightness + "%"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold; font.features: { "tnum": 1 } } }
                    AccentSlider { Layout.fillWidth: true; value: app.brightness; enabled: app.isOn; onMoved2: (v) => app.setBrightness(v) }
                }
            }
        }
    }

    /* Which devices follow */
    Card {
        Layout.fillWidth: true
        implicitHeight: targetsCol.implicitHeight + 40
        ColumnLayout {
            id: targetsCol
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Applies to"; color: theme.text; font.family: theme.display; font.pixelSize: 17; font.weight: Font.DemiBold; Layout.fillWidth: true }
                Text {
                    readonly property int included: app.targets.filter(function(t) { return t.included }).length
                    text: included + " of " + app.targets.length + " devices"
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: app.targets
                    Rectangle {
                        implicitHeight: 36
                        implicitWidth: chipRow.implicitWidth + 24
                        radius: 18
                        color: modelData.included ? Qt.rgba(1, 1, 1, 0.07) : "transparent"
                        border.color: modelData.included ? theme.lineHi : theme.line
                        opacity: modelData.included ? 1 : 0.6
                        RowLayout {
                            id: chipRow
                            anchors.centerIn: parent
                            spacing: 8
                            Icon { path: modelData.included ? icons.check : icons.device(modelData.kind); size: 14; stroke: 2.2; color: modelData.included ? theme.accent : theme.text2 }
                            Text { text: modelData.name; color: modelData.included ? theme.text : theme.text2; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.setTarget(modelData.key, !modelData.included) }
                    }
                }
            }
        }
    }
}
