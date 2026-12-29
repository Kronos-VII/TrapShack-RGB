import QtQuick
import QtQuick.Layouts
import TrapShack 1.0

/* Every reading by the part it belongs to: what it is now, and how low and
   high it has been. The parts fill as many columns as fit */
Item {
    id: all
    objectName: "allSensors"
    property var sensors: ({ parts: [] })
    property real least: 0                                      /* the panels are at least this tall together */
    readonly property var icon: ({ cpu: icons.cpu, gpu: icons.gpu, memory: icons.layers, cooling: icons.fan, board: icons.board, drive: icons.drive })
    readonly property var called: ({ cpu: "Processor", gpu: "Graphics Card", memory: "Memory", cooling: "Cooling", board: "Motherboard", drive: "Drives" })
    readonly property int columns: width < px(760) ? 1 : width < px(1180) ? 2 : 3
    readonly property real head: px(51)
    readonly property real titles: px(30)
    /* Taller lines where there is room for them */
    readonly property real line: Math.max(px(32), Math.min(px(40), (least + gap) / Math.max(1, tall)))
    readonly property real wide: px(84)                          /* a column of numbers */

    /* A drive's name without what it is and its size, unless two are told apart by that */
    function brief(name) {
        function cut(n) { return n.replace(/ (SSD|NVMe)\b/g, "").replace(/ \d+ ?[TG]B$/, "") }
        return sensors.parts.filter(function(p) { return p.kind === "drive" && cut(p.name) === cut(name) }).length > 1 ? name : cut(name)
    }
    /* Drives share a panel, a line each */
    readonly property var parts: {
        var out = [], drives = null
        for(var i = 0; i < sensors.parts.length; i++) {
            var p = sensors.parts[i]
            if(p.kind !== "drive") { out.push(p); continue }
            if(!drives) { drives = { kind: "drive", name: "", readings: [] }; out.push(drives) }
            drives.readings.push(Object.assign({}, p.readings[0], { name: brief(p.name) }))
        }
        return out
    }
    /* Which panels go in which column: each to the shortest so far. Follows only the shape, not the values */
    readonly property string shape: parts.map(function(p) { return p.kind + p.readings.length }).join() + "/" + columns
    property var places: []
    property real tall: 0
    onShapeChanged: Qt.callLater(place)
    Component.onCompleted: place()
    function place() {
        var ends = [], out = []
        for(var c = 0; c < columns; c++) ends.push(0)
        for(var i = 0; i < parts.length; i++) {
            var at = ends.indexOf(Math.min.apply(null, ends))
            out.push({ column: at, rows: ends[at] })
            ends[at] += parts[i].readings.length + panelRows
        }
        places = out
        tall = Math.max.apply(null, ends)
    }
    readonly property real panelRows: 3.4                       /* what a panel takes besides its lines, and the gap under it, in lines */
    readonly property real gap: px(16)
    implicitHeight: Math.max(least, tall * line - gap)

    function said(v, unit) {
        if(unit === "C") return Math.round(root.degrees(v)) + " " + root.degree
        if(unit === "MHz") return v >= 1000 ? (v / 1000).toFixed(2) + " GHz" : Math.round(v) + " MHz"
        if(unit === "GB") return v.toFixed(1) + " GB"
        return root.speed(v) + " " + unit
    }
    /* All of it as plain text */
    function written() {
        return parts.map(function(p) {
            return [(called[p.kind] || p.name) + (p.name !== "" && p.name !== called[p.kind] ? " (" + p.name + ")" : "")].concat(p.readings.map(function(r) {
                return "  " + r.name + ": " + said(r.value, r.unit) + "  (low " + said(r.low, r.unit) + ", high " + said(r.high, r.unit) + ")"
            })).join("\n")
        }).join("\n\n")
    }
    function tone(heat, v) { var h = heat !== "" ? app.heat(heat, v) : null; return h && h.color ? h.color : theme.text }

    Repeater {
        model: Math.min(all.parts.length, all.places.length)
        Card {
            id: panel
            readonly property var part: all.parts[index] || ({ kind: "", name: "", readings: [] })
            readonly property var place: all.places[index] || ({ column: 0, rows: 0 })
            width: (all.width - all.gap * (all.columns - 1)) / all.columns
            height: (part.readings.length + all.panelRows) * all.line - all.gap
            x: place.column * (width + all.gap); y: place.rows * all.line
            look: SurfaceArt.PanelLit

            PanelHead {
                text: all.called[panel.part.kind] || panel.part.name; icon: all.icon[panel.part.kind] || icons.pulse
                Text { visible: text !== "" && text !== all.called[panel.part.kind]; text: panel.part.name; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall; elide: Text.ElideRight; Layout.maximumWidth: panel.width - px(240) }
            }
            Repeater {
                model: ["Now", "Low", "High"]
                Text { x: panel.width - (3 - index) * all.wide - px(20); y: all.head + px(7); width: all.wide; horizontalAlignment: Text.AlignRight; text: modelData; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontTiny }
            }
            Repeater {
                model: panel.part.readings.length
                Item {
                    id: row
                    readonly property var reading: panel.part.readings[index] || ({ name: "", unit: "", heat: "", value: 0, low: 0, high: 0 })
                    x: px(22); y: all.head + all.titles + index * all.line; width: panel.width - px(42); height: all.line
                    Rectangle { visible: index > 0; width: parent.width; height: 1; color: theme.line }
                    Text { id: name; width: parent.width - all.wide * 3 - px(4); anchors.verticalCenter: parent.verticalCenter; text: row.reading.name; color: theme.text; font.family: theme.body; font.pixelSize: theme.fontSmall; elide: Text.ElideRight }
                    Repeater {
                        model: [row.reading.value, row.reading.low, row.reading.high]
                        Text {
                            x: row.width - (3 - index) * all.wide; width: all.wide; anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight
                            text: all.said(modelData, row.reading.unit); color: all.tone(row.reading.heat, modelData); opacity: index === 0 ? 1 : 0.75
                            font.family: theme.body; font.pixelSize: index === 0 ? theme.fontText : theme.fontSmall; font.weight: index === 0 ? Font.DemiBold : Font.Normal; font.features: { "tnum": 1 }
                        }
                    }
                    /* A load is also seen without reading it */
                    Rectangle {
                        visible: row.reading.unit === "%"
                        anchors.bottom: parent.bottom; anchors.bottomMargin: px(1); width: parent.width; height: px(3); radius: height / 2; color: Qt.rgba(1, 1, 1, 0.07)
                        Rectangle { width: parent.width * Math.max(0, Math.min(1, row.reading.value / 100)); height: parent.height; radius: height / 2; color: theme.accent; Behavior on width { enabled: root.inFront && !app.reducedMotion; NumberAnimation { duration: theme.move } } }
                    }
                    HoverHandler { id: over }
                    Tip { visible: over.hovered && name.truncated; text: row.reading.name; delay: 500 }
                }
            }
        }
    }
    Text { visible: all.parts.length === 0; anchors.centerIn: parent; text: app.fansProblem !== "" ? app.fansProblem : "Reading your sensors…"; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontLarge }
}
