import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Home: a glance, nothing to set. Your PC as it is lit now, the four
   numbers that matter, what is playing and what is connected */
Item {
    id: page

    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu && !f.pump })
    readonly property var pumps: app.fans.filter(function(f) { return f.pump })
    readonly property int avgRpm: {
        var n = 0, sum = 0
        for(var i = 0; i < caseFans.length; i++) if(caseFans[i].hasRpm && caseFans[i].rpm > 0) { n++; sum += caseFans[i].rpm }
        return n > 0 ? Math.round(sum / n) : 0
    }
    readonly property int pumpRpm: pumps.length > 0 && pumps[0].rpm > 0 ? Math.round(pumps[0].rpm) : 0

    /* Small windows: the panels stack and the page scrolls */
    readonly property bool narrow: width < 980
    readonly property real margin: width < 1000 ? 24 : 40
    readonly property real strip: 88
    readonly property real panels: narrow ? 2 * 196 + 16 : 196
    readonly property real heroMin: 300

    Flickable {
        id: scroller
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, column.implicitHeight + 24 + root.dockInset)
        clip: true
        interactive: contentHeight > height + 1
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            bottomPadding: root.dockInset
            policy: scroller.contentHeight > scroller.height + 1 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: 4; radius: 2; color: Qt.rgba(1, 1, 1, 0.16) }
        }

        ColumnLayout {
            id: column
            width: Math.min(scroller.width - page.margin * 2, root.pageMax)
            x: (scroller.width - width) / 2
            y: 8
            spacing: 24

            /*-----------------------------------------------*\
            | Your PC, lit by your lighting. No card: it is   |
            | the page                                        |
            \*-----------------------------------------------*/
            PcScene {
                id: pc
                ground: theme.bg0
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(page.heroMin, Math.min(620, scroller.height - root.dockInset - page.strip - page.panels - 24 * 2 - 16))
                effect: app.effect
                color: app.color
                brightness: app.isOn ? Math.max(25, app.brightness) : 0
                speed: app.speed
                cpuTemp: app.cpuTemp > 0 ? Math.round(app.cpuTemp) : 0
                animate: root.inFront
            }

            /*-----------------------------------------------*\
            | The numbers                                     |
            \*-----------------------------------------------*/
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: page.strip
                spacing: 0
                Readout { first: true; label: "CPU"; value: app.cpuTemp > 0 ? Math.round(app.cpuTemp) : -1; unit: "°C"; hot: app.cpuTemp >= 85 }
                Readout { label: "GPU"; value: app.gpuTemp > 0 ? Math.round(app.gpuTemp) : -1; unit: "°C"; hot: app.gpuTemp >= 83 }
                Readout { label: "FANS"; value: page.avgRpm > 0 ? page.avgRpm : -1; unit: "RPM" }
                Readout {
                    label: page.pumpRpm > 0 ? "PUMP" : "LIQUID"
                    value: page.pumpRpm > 0 ? page.pumpRpm : (app.liquidTemp > 0 ? Math.round(app.liquidTemp) : -1)
                    unit: page.pumpRpm > 0 ? "RPM" : "°C"
                    hot: page.pumpRpm === 0 && app.liquidTemp >= 45
                    last: true
                }
            }

            /*-----------------------------------------------*\
            | What is playing, and what is connected          |
            \*-----------------------------------------------*/
            GridLayout {
                Layout.fillWidth: true
                columns: page.narrow ? 1 : 2
                rowSpacing: 16
                columnSpacing: 16

                Panel {
                    Layout.fillWidth: page.narrow
                    Layout.preferredWidth: page.narrow ? -1 : Math.round((column.width - 16) * 0.62)
                    Layout.preferredHeight: 196
                    title: "ACTIVE EFFECT"
                    action: "Change"
                    onActionClicked: root.openLighting("effects")

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0
                        /* The effect's own symbol, playing, beside its name */
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16
                            Rectangle {
                                width: 56; height: 56; radius: theme.r
                                color: theme.bg2
                                EffectLogo {
                                    anchors.centerIn: parent; width: 40; height: 40
                                    effect: app.effect
                                    color: app.usesColor ? app.color : theme.accent
                                    animate: root.inFront && app.isOn
                                    opacity: app.isOn ? 1 : 0.35
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Text {
                                    Layout.fillWidth: true
                                    text: app.isOn ? app.lookTitle : "Lights off"
                                    color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: app.isOn ? app.lookDetail : "Press the power button below to bring them back."
                                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                        RowLayout {
                            Layout.topMargin: 16
                            spacing: 32
                            Stat { label: "BRIGHTNESS"; value: app.isOn ? app.brightness + "%" : "--" }
                            Stat { label: "SPEED"; value: app.usesSpeed ? app.speed + "%" : "--" }
                            Stat { visible: app.usesColor; label: "COLOUR"; value: String(app.color).toUpperCase(); swatch: app.color }
                        }
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 196
                    title: root.scanShown ? "LOOKING FOR DEVICES" : (app.deviceCount === 1 ? "1 DEVICE" : app.deviceCount + " DEVICES")
                    action: "Manage"
                    onActionClicked: root.go("devices")

                    Column {
                        anchors.fill: parent
                        spacing: 0
                        clip: true
                        Repeater {
                            model: app.devices.slice(0, 4)
                            Item {
                                width: parent.width; height: 32
                                Rectangle { width: 6; height: 6; radius: 3; anchors.verticalCenter: parent.verticalCenter; color: theme.good }
                                Text {
                                    x: 16; anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - 16 - leds.width - 12
                                    text: modelData.name
                                    color: dm.containsMouse ? theme.text : theme.text2
                                    font.family: theme.body; font.pixelSize: 13; elide: Text.ElideRight
                                }
                                Text {
                                    id: leds
                                    anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.leds + " LEDS"
                                    color: theme.text3; font.family: theme.mono; font.pixelSize: 11
                                }
                                Clickable { id: dm; name: modelData.name; round: 4; anchors.fill: parent; onClicked: app.openDevice(modelData.index) }
                            }
                        }
                        Text {
                            visible: app.deviceCount > 4
                            topPadding: 6
                            text: "+" + (app.deviceCount - 4) + " more"
                            color: theme.muted; font.family: theme.body; font.pixelSize: 12
                        }
                        Text {
                            visible: app.deviceCount === 0 && !root.scanShown
                            text: "Nothing found yet."
                            color: theme.text2; font.family: theme.body; font.pixelSize: 13
                        }
                    }
                }
            }
        }
    }

    /* One number in the strip: a small label, then the value, large and mono */
    component Readout: Item {
        id: ro
        property string label
        property int value: -1
        property string unit
        property bool hot: false
        property bool last: false
        property bool first: false
        Layout.fillWidth: true
        Layout.fillHeight: true
        Rectangle { visible: !ro.last; anchors.right: parent.right; width: 1; height: parent.height - 16; anchors.verticalCenter: parent.verticalCenter; color: theme.line }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left; anchors.leftMargin: ro.first ? 0 : 24
            spacing: 6
            Text { text: ro.label; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
            Row {
                spacing: 6
                Text {
                    text: ro.value >= 0 ? String(Math.round(ro.value)) : "--"
                    color: ro.hot ? theme.accent : theme.text
                    font.family: theme.mono; font.pixelSize: 28; font.weight: Font.Light
                }
                Text { anchors.baseline: parent.children[0].baseline; text: ro.unit; color: theme.text3; font.family: theme.mono; font.pixelSize: 13 }
            }
        }
    }

    /* A flat panel with a small title and one link */
    component Panel: Rectangle {
        id: pn
        property string title
        property string action
        signal actionClicked()
        default property alias content: body.data
        radius: theme.r
        color: theme.bg1
        Text { x: 24; y: 20; text: pn.title; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 24; y: 18
            text: pn.action
            color: am.containsMouse ? theme.text : theme.text2
            font.family: theme.body; font.pixelSize: 13
            Clickable { id: am; name: pn.action; round: 4; anchors.fill: parent; anchors.margins: -6; onClicked: pn.actionClicked() }
        }
        Item { id: body; anchors.fill: parent; anchors.margins: 24; anchors.topMargin: 52 }
    }

    /* A small labelled value */
    component Stat: Column {
        id: stat
        property string label
        property string value
        /* A colour value shows a small square of the colour itself */
        property color swatch: "transparent"
        spacing: 4
        Text { text: stat.label; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Medium; font.letterSpacing: 0.5 }
        Row {
            spacing: 8
            Rectangle { visible: stat.swatch.a > 0; width: 12; height: 12; radius: 2; anchors.verticalCenter: parent.verticalCenter; color: stat.swatch }
            Text { text: stat.value; color: theme.text; font.family: theme.mono; font.pixelSize: 14 }
        }
    }
}
