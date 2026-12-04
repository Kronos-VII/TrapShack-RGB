import QtQuick
import QtQuick.Layouts

ScrollPage {
    id: page
    property string selId: ""
    readonly property var selected: {
        for(var i = 0; i < app.fans.length; i++) if(app.fans[i].id === selId) return app.fans[i]
        return app.fans.length > 0 ? app.fans[0] : null
    }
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
        actions: [
            Text { text: "Fan control"; color: theme.text2; font.family: theme.body; font.pixelSize: 13 },
            Toggle { checked: app.fansEnabled; onToggled: (on) => app.setFansEnabled(on) }
        ]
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

    /* Fans: pick one on the left, shape it on the right */
    RowLayout {
        Layout.fillWidth: true
        visible: app.fans.length > 0
        spacing: 16

        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: 360
            Layout.maximumWidth: 360
            Layout.alignment: Qt.AlignTop
            spacing: 8
            Text { text: "YOUR FANS"; color: theme.muted; font.family: theme.body; font.pixelSize: 11; font.weight: Font.Bold; font.letterSpacing: 2; Layout.bottomMargin: 4 }
            Repeater {
                model: app.fans
                FanRow {
                    Layout.fillWidth: true
                    fan: modelData
                    selected: page.selected && page.selected.id === modelData.id
                    onClicked: page.selId = modelData.id
                }
            }
        }

        CurveCard {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            fan: page.selected
        }
    }
}
