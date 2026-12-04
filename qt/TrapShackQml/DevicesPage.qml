import QtQuick
import QtQuick.Layouts

ScrollPage {
    id: page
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
        subtitle: app.scanning ? "Scanning for hardware…" : app.deviceCount + " connected. Open one to set its own colours or zones."
        actions: [ Btn { text: app.scanning ? "Scanning…" : "Rescan"; icon: icons.refresh; onClicked: app.rescan() } ]
    }

    Segmented {
        visible: page.kinds.length > 2
        options: page.kinds
        current: page.filter
        onPicked: (v) => page.filter = v
    }

    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(1, Math.floor(width / 330))
        columnSpacing: 16; rowSpacing: 16
        Repeater {
            model: page.shown
            DeviceTile { Layout.fillWidth: true; device: modelData }
        }
    }

    EmptyState {
        visible: app.deviceCount === 0
        icon: icons.devices
        title: app.scanning ? "Looking for your RGB hardware…" : "No devices found yet"
        text: app.scanning ? "This takes a few seconds." : "Close other RGB apps like Armoury Crate or iCUE so TrapShack can reach your hardware, then rescan."
        action: app.scanning ? "" : "Rescan"
        onActed: app.rescan()
    }
}
