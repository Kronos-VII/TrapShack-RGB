import QtQuick
import QtQuick.Layouts

ScrollPage {
    id: page
    objectName: "devicesPage"
    property string filter: ""
    readonly property var kinds: {
        var seen = {}, out = [{ text: "All", value: "" }]
        for(var i = 0; i < app.devices.length; i++) {
            var d = app.devices[i]
            if(!seen[d.kind]) { seen[d.kind] = true; out.push({ text: d.type, value: d.kind }) }
        }
        return out
    }
    readonly property var shown: app.devices.filter(function(d) { return page.filter === "" || d.kind === page.filter })

    PageHeader {
        title: "Devices"
        subtitle: root.scanShown ? "Scanning for hardware…" : app.deviceCount + " connected. Open one to set its own colours or zones."
        actions: [ Btn { text: app.userScan ? "Scanning…" : "Rescan"; icon: icons.refresh; onClicked: app.rescan() } ]
    }

    Segmented {
        visible: page.kinds.length > 2
        options: page.kinds
        current: page.filter
        onPicked: (v) => page.filter = v
    }

    /* A rescan you asked for: a thin line runs under the header */
    Item {
        visible: app.userScan && app.deviceCount > 0
        Layout.fillWidth: true
        implicitHeight: 2
        Rectangle { anchors.fill: parent; radius: 1; color: theme.line }
        Rectangle {
            id: runner
            width: parent.width * 0.25; height: 2; radius: 1
            color: theme.accent
            NumberAnimation on x { from: -runner.width; to: runner.parent.width; duration: 1100; loops: Animation.Infinite; running: runner.visible; easing.type: Easing.InOutCubic }
        }
    }

    /* Nothing yet and still looking: placeholder tiles */
    GridLayout {
        visible: root.scanShown && app.deviceCount === 0
        Layout.fillWidth: true
        columns: Math.max(1, Math.floor(width / 330))
        columnSpacing: 16; rowSpacing: 16
        Repeater {
            model: 6
            Shimmer { Layout.fillWidth: true; implicitHeight: 128; radius: theme.r; opacity: 1 - index * 0.12 }
        }
    }

    /* Devices in even rows: six are 3 + 3, never 4 + 2 */
    GridLayout {
        Layout.fillWidth: true
        columns: root.evenColumns(page.shown.length, Math.max(1, Math.floor((parent.width + 16) / 330)))
        columnSpacing: 16; rowSpacing: 16
        Repeater {
            model: page.shown
            DeviceTile { Layout.fillWidth: true; Layout.preferredWidth: 300; device: modelData }
        }
    }

    EmptyState {
        visible: app.deviceCount === 0 && !app.scanning
        icon: icons.devices
        title: app.scanning ? "Looking for your RGB hardware…" : "No devices found yet"
        text: app.scanning ? "This takes a few seconds." : "Close other RGB apps like Armoury Crate or iCUE so TrapShack can reach your hardware, then rescan."
        action: app.scanning ? "" : "Rescan"
        onActed: app.rescan()
    }

    PeripheralsCard { objectName: "peripherals"; Layout.fillWidth: true }
}
