import QtQuick
import QtQuick.Layouts

Page {
    id: page
    readonly property var sourceOptions: [
        { text: "Follow CPU",     value: "cpu" },
        { text: "Follow GPU",     value: "gpu" },
        { text: "Hottest of both", value: "max" },
        { text: "Motherboard (BIOS)", value: "bios" }
    ]

    PageHeader {
        title: "Fan Control"
        subtitle: app.fansEnabled ? "Fans follow temperature smoothly. Graphics card fans stay with the NVIDIA driver on presets."
                                  : "Fan control is off: your motherboard is in charge."
        RowLayout {
            spacing: 10
            Text { text: "Fan control"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
            Toggle { checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on) }
        }
    }

    /* Problem */
    Card {
        visible: app.fansProblem !== ""
        Layout.fillWidth: true
        implicitHeight: problemCol.implicitHeight + 44
        border.color: Qt.rgba(0.96, 0.62, 0.04, 0.35)
        ColumnLayout {
            id: problemCol
            anchors.fill: parent; anchors.margins: 22
            spacing: 6
            RowLayout {
                spacing: 10
                Icon { path: icons.alert; size: 20; color: "#F59E0B" }
                Text { text: app.fansProblem; color: theme.text; font.family: theme.display; font.pixelSize: 18; font.weight: Font.DemiBold }
            }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: app.fansProblemText; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
        }
    }

    /* Preset + temperatures */
    RowLayout {
        Layout.fillWidth: true
        spacing: 16
        visible: app.fansProblem === ""

        Card {
            Layout.fillWidth: true
            implicitHeight: 196
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 22
                spacing: 14
                Text { text: "PRESET"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold; font.letterSpacing: 1.2 }
                Segmented {
                    enabled: app.fansEnabled
                    opacity: app.fansEnabled ? 1 : 0.5
                    options: [
                        { text: "Quiet", value: "quiet" }, { text: "Balanced", value: "balanced" },
                        { text: "Performance", value: "performance" }, { text: "Full speed", value: "full" },
                        { text: "Custom", value: "custom" }
                    ]
                    current: app.fanPreset
                    onPicked: (v) => app.setFanPreset(v)
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    color: theme.text2; font.family: theme.body; font.pixelSize: 13
                    text: app.fanPreset === "quiet" ? "Near silent and cool enough. Ramps gently and ignores short spikes."
                        : app.fanPreset === "balanced" ? "Quiet at idle, cool while gaming."
                        : app.fanPreset === "performance" ? "Cooler under load, reacts fast."
                        : app.fanPreset === "full" ? "Every case fan at 100%."
                        : "Your own curves for each fan."
                }
                Item { Layout.fillHeight: true }
                RowLayout {
                    spacing: 14
                    Toggle { checked: app.fanSync; onToggled: (on) => app.setFanSync(on) }
                    Text { text: "Match fan speeds"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.Medium }
                    Text { text: "slows faster fans to the slowest"; color: theme.muted; font.family: theme.body; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    Btn { text: "Edit curves"; variant: "ghost"; implicitHeight: 34; onClicked: app.openPage("fans-classic") }
                }
            }
        }

        Repeater {
            model: [
                { name: "CPU", t: app.cpuTemp, detail: app.cpuName },
                { name: "GPU", t: app.gpuTemp, detail: app.gpuName }
            ]
            Card {
                Layout.preferredWidth: 210
                implicitHeight: 196
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 16
                    spacing: 6
                    Ring {
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: 118; implicitHeight: 118; thickness: 10; labelSize: 26
                        value: modelData.t / 100
                        color: theme.tempColor(modelData.t)
                        label: modelData.t > 0 ? Math.round(modelData.t) + "°" : "—"
                    }
                    Text { Layout.alignment: Qt.AlignHCenter; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 14; font.weight: Font.DemiBold }
                    Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: modelData.detail; color: theme.text2; font.family: theme.body; font.pixelSize: 11; elide: Text.ElideRight }
                }
            }
        }
    }

    /* Fans */
    Text {
        visible: app.fans.length > 0
        text: "Your fans"
        color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.DemiBold
    }
    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(1, Math.floor(width / 340))
        columnSpacing: 16; rowSpacing: 16

        Repeater {
            model: app.fans
            Card {
                id: fanCard
                readonly property bool gpuDriver: modelData.gpu && modelData.cardAuto
                readonly property color fanColor: modelData.gpu ? "#22C55E" : (modelData.pump ? "#06B6D4" : theme.accent)
                readonly property real pct: modelData.percent
                Layout.fillWidth: true
                implicitHeight: 168

                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 18
                    spacing: 12
                    RowLayout {
                        spacing: 16
                        SpinningFan { size: 72; rpm: modelData.rpm; color: fanCard.fanColor }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text { Layout.fillWidth: true; text: modelData.name; color: theme.text; font.family: theme.body; font.pixelSize: 15; font.weight: Font.DemiBold; elide: Text.ElideRight }
                            Text { Layout.fillWidth: true; text: modelData.hardware; color: theme.muted; font.family: theme.body; font.pixelSize: 11; elide: Text.ElideRight }
                            RowLayout {
                                spacing: 6
                                Text {
                                    text: modelData.hasRpm && modelData.rpm >= 0 ? Math.round(modelData.rpm).toLocaleString(Qt.locale(), "f", 0) : "—"
                                    color: theme.text; font.family: theme.display; font.pixelSize: 26; font.weight: Font.Bold
                                }
                                Text { text: "RPM"; color: theme.text2; font.family: theme.body; font.pixelSize: 12; Layout.alignment: Qt.AlignBaseline }
                            }
                        }
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: pctText.implicitWidth + 18; implicitHeight: 26; radius: 13
                            color: Qt.rgba(fanCard.fanColor.r, fanCard.fanColor.g, fanCard.fanColor.b, 0.16)
                            Text { id: pctText; anchors.centerIn: parent; text: fanCard.pct >= 0 ? Math.round(fanCard.pct) + "%" : "Auto"; color: fanCard.fanColor; font.family: theme.body; font.pixelSize: 12; font.weight: Font.Bold }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true; height: 6; radius: 3
                        color: Qt.rgba(1, 1, 1, 0.08)
                        Rectangle {
                            height: parent.height; radius: 3
                            width: parent.width * Math.max(0, Math.min(1, fanCard.pct / 100))
                            color: fanCard.fanColor
                            Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Dropdown {
                            visible: !fanCard.gpuDriver
                            Layout.fillWidth: true
                            enabled: app.fansEnabled
                            model: page.sourceOptions
                            currentIndex: {
                                var v = modelData.mode === "auto" ? "bios" : (modelData.source || "cpu")
                                for(var i = 0; i < page.sourceOptions.length; i++) if(page.sourceOptions[i].value === v) return i
                                return 0
                            }
                            onActivated: (i) => app.setFanSource(modelData.id, page.sourceOptions[i].value)
                        }
                        Text {
                            visible: fanCard.gpuDriver
                            Layout.fillWidth: true
                            text: "Controlled by the NVIDIA driver"
                            color: theme.text2; font.family: theme.body; font.pixelSize: 12
                        }
                        Btn { text: "Identify"; variant: "ghost"; implicitHeight: 36; onClicked: app.identifyFan(modelData.id) }
                    }
                }
            }
        }
    }
}
