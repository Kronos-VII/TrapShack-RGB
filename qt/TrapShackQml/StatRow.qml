import QtQuick
import QtQuick.Layouts

/* The four readings that matter. A PC without liquid cooling has its fans and
   memory in the place of the liquid and the pump */
GridLayout {
    id: row
    readonly property bool pump: root.pumps.length > 0 || (app.fans.length === 0 && root.wet)
    Layout.fillWidth: true
    columns: width < px(1152) ? 2 : 4
    columnSpacing: px(18); rowSpacing: px(18)

    Stat {
        icon: icons.cpu; label: "CPU"; value: root.shown(app.cpuTemp); unit: root.degree; celsius: app.cpuTemp
        detail: app.cpuLoad >= 0 ? Math.round(app.cpuLoad) + " % Load" : ""; corner: root.watts(app.cpuPower); series: "cpu"
    }
    Stat {
        icon: icons.gpu; label: "GPU"; value: root.shown(app.gpuTemp); unit: root.degree; celsius: app.gpuTemp
        detail: app.gpuLoad >= 0 ? Math.round(app.gpuLoad) + " % Load" : ""; corner: root.watts(app.gpuPower); series: "gpu"
    }
    Stat {
        icon: root.wet ? icons.drop : icons.fan; label: root.wet ? "Liquid" : "Fans"; celsius: root.wet ? app.liquidTemp : -1
        value: root.wet ? root.shown(app.liquidTemp) : root.speed(root.fanRpm); unit: root.wet ? root.degree : "RPM"
        detail: root.wet ? (app.liquidTemp > 0 ? "AIO Coolant" : "") : root.fanRpm >= 0 ? "Average" : ""; series: root.wet ? "liquid" : "fans"
    }
    Stat {
        icon: row.pump ? icons.cooler : icons.gauge; label: row.pump ? "Pump" : "Memory"
        value: root.speed(row.pump ? root.pumpRpm : root.memoryLoad); unit: row.pump ? "RPM" : "%"
        detail: row.pump ? (root.pumpRpm >= 0 ? "AIO Pump" : "") : app.memoryTotal > 0 ? "of " + Math.round(app.memoryTotal) + " GB" : ""; series: row.pump ? "pump" : "memory"
    }

    component Stat: StatCard { Layout.fillWidth: true; Layout.preferredWidth: px(13); open: "temps" }
}
