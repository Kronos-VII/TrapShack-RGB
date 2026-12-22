import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Item {
    id: root
    property string page: "home"
    readonly property var qmlPages: ["home", "lighting", "fans", "aio", "screens", "temps", "devices", "devices-detail", "settings"]
    property string lightingView: "effects"     /* the open tab of RGB Lighting: effects, colour, zones or advanced */

    /* The side bar, in order; Ctrl+1..7 follow it and Ctrl+, opens Settings */
    readonly property var sidePages: [
        { page: "home",     label: "Overview",            icon: icons.home },
        { page: "lighting", label: "RGB Lighting",        icon: icons.colour },
        { page: "fans",     label: "Fan & Pump",          icon: icons.fan },
        { page: "aio",      label: "AIO Display",         icon: icons.screen },
        { page: "screens",  label: "Temperature Display", icon: icons.barscreen },
        { page: "temps",    label: "Monitoring",          icon: icons.pulse },
        { page: "devices",  label: "Devices",             icon: icons.cpu },
        { page: "settings", label: "Settings",            icon: icons.settings }
    ]

    /* Scanning shows only when it matters: nothing found yet, or a rescan
       you asked for, and only once it has taken longer than a moment.
       The quiet check at every start stays out of sight */
    property bool scanLong: false
    Timer { interval: 700; running: app.scanning; onTriggered: root.scanLong = true; onRunningChanged: if(!running) root.scanLong = false }
    readonly property bool scanShown: app.scanning && scanLong && (app.deviceCount === 0 || app.userScan)

    /*---------------------------------------------------*\
    | The last hour of every reading, and the highest each |
    | has been since the app started. Kept here so they    |
    | survive page changes; nothing read shows as a gap    |
    \*---------------------------------------------------*/
    property var history: []            /* { t, cpu, gpu, liquid, cpuLoad, gpuLoad, memory, fans, pump } */
    property var highest: ({})          /* reading name -> highest */
    property real lastSample: 0
    property int refreshSeconds: app.uiSetting("refresh_seconds", 1)      /* between readings while you watch them */
    property int historyMinutes: app.uiSetting("history_minutes", 30)     /* how far back the charts look */

    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu && !f.pump })
    readonly property var pumps: app.fans.filter(function(f) { return f.pump })
    readonly property int fanRpm: average(caseFans, "rpm")
    readonly property int fanPercent: average(caseFans, "percent")
    readonly property int pumpRpm: average(pumps, "rpm")
    readonly property int pumpPercent: average(pumps, "percent")
    readonly property real memoryLoad: app.memoryTotal > 0 && app.memoryUsed >= 0 ? app.memoryUsed / app.memoryTotal * 100 : -1
    /* A stopped fan counts as 0. -1: none of them reports it */
    function average(list, name) {
        var n = 0, sum = 0
        for(var i = 0; i < list.length; i++) if(list[i][name] >= 0) { n++; sum += list[i][name] }
        return n > 0 ? Math.round(sum / n) : -1
    }
    function peak(key, unit) { return highest[key] > 0 ? "Highest " + Math.round(highest[key]) + unit : "" }
    readonly property var temperatureLines: [
        { key: "cpu",    name: "CPU",    color: theme.accent, on: true,                value: app.cpuTemp },
        { key: "gpu",    name: "GPU",    color: theme.second, on: true,                value: app.gpuTemp },
        { key: "liquid", name: "Liquid", color: theme.third,  dashed: true, on: app.liquidTemp > 0,  value: app.liquidTemp }
    ]
    function shown(v) { return v > 0 ? String(Math.round(v)) : "--" }
    function speed(v) { return v >= 0 ? String(Math.round(v)) : "--" }       /* 0 is a fan standing still */
    /* A reading of 0 is real for loads and speeds, and none at all for temperatures */
    function real(key, v) { return v > 0 || (v === 0 && ["cpu", "gpu", "liquid"].indexOf(key) < 0) }

    Connections {
        target: app
        function onFansChanged() {
            var now = Date.now()
            if(now - root.lastSample < root.refreshSeconds * 1000 - 100) return
            root.lastSample = now
            var sample = { t: now, cpu: app.cpuTemp, gpu: app.gpuTemp, liquid: app.liquidTemp, cpuLoad: app.cpuLoad, gpuLoad: app.gpuLoad,
                           memory: root.memoryLoad, fans: root.fanRpm, pump: root.pumpRpm }
            var h = root.history.slice()
            h.push(sample)
            while(now - h[0].t > 3600000) h.shift()
            root.history = h
            var top = Object.assign({}, root.highest)
            function keep(name, v) { if(v > 0 && !(top[name] >= v)) top[name] = v }
            for(var key in sample) if(key !== "t") keep(key, sample[key])
            for(var i = 0; i < app.fans.length; i++) keep("fan:" + app.fans[i].id, app.fans[i].rpm)
            root.highest = top
        }
    }

    /* A reading over the last minutes as chart points (x, y, x, y ... from 0
       to 1), thinned to what a chart can show. Temperatures of 0 and breaks in
       the readings are gaps */
    function series(key, minutes, lo, hi) {
        var out = []
        if(history.length < 2) return out
        var now = history[history.length - 1].t, span = minutes * 60000, first = 0
        while(now - history[first].t > span) first++
        var step = Math.max(1, Math.ceil((history.length - first) / 240)), before = 0
        for(var i = first; i < history.length; i += step) {
            var sum = 0, n = 0, end = Math.min(history.length, i + step)
            for(var k = i; k < end; k++) { var v = history[k][key]; if(real(key, v)) { sum += v; n++ } }
            var t = history[end - 1].t, x = 1 - (now - t) / span
            if(before > 0 && t - before > 45000 * step) out.push(x, -1)
            before = t
            out.push(x, n > 0 ? Math.max(0, Math.min(1, (sum / n - lo) / (hi - lo))) : -1)
        }
        return out
    }
    /* The lowest and highest reading over the last minutes; the lowest is the greater when there is none */
    function extremes(key, minutes) {
        var lo = Infinity, hi = -Infinity, from = Date.now() - minutes * 60000
        for(var i = history.length - 1; i >= 0 && history[i].t >= from; i--) {
            var v = history[i][key]
            if(real(key, v)) { lo = Math.min(lo, v); hi = Math.max(hi, v) }
        }
        return [lo, hi]
    }
    /* From a little under its lowest to a little over its highest, at least this far apart */
    function rangeOf(key, minutes, least) {
        var ends = extremes(key, minutes), lo = ends[0], hi = ends[1]
        if(lo > hi) return [0, 1]
        var spare = Math.max(0, least - (hi - lo)) / 2 + (hi - lo) * 0.15
        return [Math.max(0, lo - spare), hi + spare]
    }

    /* Coolers have a pump; a screen on its own does not */
    readonly property var aios: screens.coolers.filter(function(c) { return c.pump_floor !== undefined })
    readonly property var bars: screens.coolers.filter(function(c) { return c.pump_floor === undefined })
    function screenSize(cooler) { 
        if(!cooler.screen) return "Screen"
        return Math.max(cooler.screen.width, cooler.screen.height) + " \u00d7 " + Math.min(cooler.screen.width, cooler.screen.height)
    }
    /* A live face, drawn exactly as the screen shows it. tick asks for a fresh one */
    function faceSource(cooler, face, tick) {
        return "image://screens/face/" + face + "/" + cooler.key + "/" + String(app.accent).substring(1)
             + "/" + app.cpuTemp + "/" + app.gpuTemp + "/" + app.cpuLoad + "/" + app.gpuLoad
             + "/" + tick + "/" + (cooler.turn || 0) + cooler.fahrenheit + cooler.clock12 + "/" + screens.revision
    }
    /* What is connected, in words */
    function coolerState(cooler) {
        switch(cooler.state) {
        case "ready":   return { text: "Connected", shade: theme.good }
        case "standby": return { text: "Off here", shade: theme.muted }
        default:        return { text: "Not answering", shade: theme.warn }
        }
    }

    /* The picture that stands for a lit device */
    function pictureOf(device) {
        switch(device.kind) {
        case "board": case "ram": case "gpu": case "strip": case "keyboard": case "mouse": return device.kind
        case "light":    return "strip"
        case "mousemat": return "mouse"
        case "laptop":   return "keyboard"
        case "cooler":   return /ryujin|kraken|aio|liquid|hydro/i.test(device.name) ? "cooler" : "fans"
        default:         return "hub"
        }
    }

    function go(p) {
        page = p
        app.openPage(qmlPages.indexOf(p) >= 0 ? "" : p)
        updateClassicArea()
    }
    function saveLights() { saveSheet.open() }
    function openLighting(view) { lightingView = view; go("lighting") }
    signal settingsAsked(string section)
    function openSettings(section) { app.setUiSetting("settings_section", section); settingsAsked(section); go("settings") }

    function updateClassicArea() {
        /* Lines older pages up with the new ones, the same width cap included */
        var pos = contentArea.mapToItem(root, 0, 0)
        var w = Math.min(contentArea.width - root.pageMargin * 2, root.pageMax)
        app.setClassicArea(pos.x + (contentArea.width - w) / 2, pos.y, w, contentArea.height - 12)
    }

    /*---------------------------------------------------*\
    | Design tokens. An Item so the accent can fade from   |
    | one colour to the next                               |
    \*---------------------------------------------------*/
    Item {
        id: theme
        visible: false
        /* With "Match the app to my lighting" on and a scene like Rainbow
           playing, the accent flows slowly through the scene's colours: a
           full lap every 18 seconds, a dozen small steps a second, paused
           while the app is in the background */
        readonly property var  palette: app.accentPalette
        readonly property bool cycling: app.accentCycles && palette.length >= 2
        property real phase: 0
        Timer {
            interval: 80; repeat: true
            running: theme.cycling && root.inFront && !app.reducedMotion
            onTriggered: theme.phase = (theme.phase + interval / 18000) % 1
        }
        function flow(p) {
            var list = theme.palette, n = list ? list.length : 0
            /* The palette can change a moment before "cycling" does: never hand back nothing */
            if(n < 2) return app.accent
            var x = (p % 1) * n, i = Math.floor(x) % n, f = x - Math.floor(x)
            var a = list[i], b = list[(i + 1) % n]
            return Qt.rgba(a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f, 1)
        }
        property color accent: cycling ? flow(phase) : app.accent
        Behavior on accent { enabled: !theme.cycling; ColorAnimation { duration: 450; easing.type: Easing.InOutCubic } }
        /* A step further round the same scene, so its colours sit side by side like an aurora */
        readonly property color accent2: cycling ? flow(phase + 0.22) : accent
        /* The second and third line of a chart, clear of any accent: a pale
           accent gets the red of the logo beside it. The third is dashed too */
        readonly property color second: accent.hslLightness > 0.75 || accent.hsvSaturation < 0.25 ? "#EF1730" : "#F2F3F5"
        readonly property color third:  "#8A8F9C"
        /* Grounds, darkest first */
        readonly property color bg0:     "#0C0D10"
        readonly property color bg1:     "#101216"
        readonly property color bg2:     "#1C1F25"    /* over other things: menus, hints */
        readonly property color text:    "#F2F3F5"
        readonly property color text2:   "#A0A3AD"
        readonly property color soft:    "#D3D5DB"    /* names at rest: a breath under the text */
        readonly property color muted:   "#868A95"    /* labels: still 4.5:1 on the panels */
        readonly property real  r:       8            /* buttons and inputs */
        readonly property real  rSmall:  6
        readonly property real  rTile:   10           /* cards inside a panel */
        readonly property real  rHero:   12           /* panels */
        /* Status colours: fine, needs a look, problem */
        readonly property color good:    "#36C76C"
        readonly property color warn:    "#E6AC42"
        readonly property color bad:     "#F05252"
        readonly property color hover:   Qt.rgba(1, 1, 1, 0.04)
        readonly property color lift:    Qt.rgba(1, 1, 1, 0.07)
        readonly property color grid:    Qt.rgba(1, 1, 1, 0.055)
        readonly property color line:    "#2B2D34"
        readonly property color lineHi:  "#363941"
        readonly property color thumb:   "#4A4E59"    /* scroll bars */
        /* Space between panels */
        readonly property real  gap:     12
        /* How long things take to change; at once when Windows is set to show no animations */
        readonly property int   quick:   app.reducedMotion ? 0 : 120
        readonly property int   move:    app.reducedMotion ? 0 : 160
        /* The face Windows itself uses, the bundled one elsewhere */
        readonly property string body:    Qt.platform.os === "windows" ? "Segoe UI" : "Inter"
        readonly property string display: body
        function tint(a) { return Qt.rgba(accent.r, accent.g, accent.b, a) }
    }

    /*---------------------------------------------------*\
    | Icons: 24 x 24 stroke paths                         |
    \*---------------------------------------------------*/
    QtObject {
        id: icons
        readonly property string home:     "M3 11L12 4L21 11L21 20C21 20.55 20.55 21 20 21L15 21L15 15L9 15L9 21L4 21C3.45 21 3 20.55 3 20Z"
        readonly property string effects:  "M12 3l2.2 5.3L20 9l-4.4 3.8L17 19l-5-3-5 3 1.4-6.2L4 9l5.8-.7z"
        readonly property string colour:   "M12 3C7.03 3 3 7.03 3 12C3 16.97 7.03 21 12 21C13.1 21 13.6 20.2 13.6 19.4C13.6 18.5 13 18.1 13 17.3C13 16.4 13.7 15.7 14.6 15.7L17 15.7C19.21 15.7 21 13.91 21 11.7C21 7 17 3 12 3ZM7.5 11.5L7.51 11.5M10 7.5L10.01 7.5M15 7.5L15.01 7.5"
        readonly property string looks:    "M12 3l9 5-9 5-9-5 9-5zM3 13l9 5 9-5"
        readonly property string devices:  "M8 4v3M16 4v3M8 17v3M16 17v3M4 8h3M4 16h3M17 8h3M17 16h3M7 7h10v10H7z"
        readonly property string fan:      "M12 10.1C13.05 10.1 13.9 10.95 13.9 12C13.9 13.05 13.05 13.9 12 13.9C10.95 13.9 10.1 13.05 10.1 12C10.1 10.95 10.95 10.1 12 10.1ZM10.6 10.4C8 8.6 7.6 3 12 3C16.4 3 16 8.6 13.4 10.4M13.6 10.6C15.4 8 21 7.6 21 12C21 16.4 15.4 16 13.6 13.4M13.4 13.6C16 15.4 16.4 21 12 21C7.6 21 8 15.4 10.6 13.6M10.4 13.4C8.6 16 3 16.4 3 12C3 7.6 8.6 8 10.4 10.6"
        readonly property string settings: "M12 8.6C13.88 8.6 15.4 10.12 15.4 12C15.4 13.88 13.88 15.4 12 15.4C10.12 15.4 8.6 13.88 8.6 12C8.6 10.12 10.12 8.6 12 8.6ZM10.3 2.9H13.7L14.3 5.5L16.3 6.4L18.6 5L21 7.4L19.6 9.7L20.4 11.6L21.1 13.7L18.9 14.6L18.1 16.4L19.3 18.8L16.9 21.1L14.6 19.7L12.9 20.4L12.2 21.1H10.3L9.7 18.6L7.7 17.7L5.4 19.1L3 16.7L4.4 14.4L3.5 12.4L2.9 10.3L5.5 9.6L6.3 7.6L4.9 5.3L7.3 2.9L9.6 4.3Z"
        readonly property string power:    "M12 3L12 11M6.3 7.3C3.21 10.44 3.24 15.48 6.36 18.58C9.48 21.69 14.52 21.69 17.64 18.58C20.76 15.48 20.79 10.44 17.7 7.3"
        readonly property string chevron:  "M6 9l6 6 6-6"
        readonly property string refresh:  "M20 11C19.96 7.19 17.23 3.93 13.48 3.22C9.73 2.52 6.01 4.56 4.58 8.09C3.15 11.63 4.42 15.68 7.61 17.77C10.8 19.87 15.02 19.42 17.7 16.7M20 4L20 11L13 11"
        readonly property string alert:    "M12 8L12 13M12 16.5L12.01 16.5M10.3 3.9L2.4 18C2.05 18.61 2.04 19.37 2.39 19.99C2.74 20.6 3.39 20.99 4.1 21L19.9 21C20.61 20.99 21.26 20.6 21.61 19.99C21.96 19.37 21.95 18.61 21.6 18L13.7 3.9C13.34 3.31 12.69 2.95 12 2.95C11.31 2.95 10.66 3.31 10.3 3.9Z"
        readonly property string bell:     "M18 9C18 5.7 15.3 3.4 12 3.4C8.7 3.4 6 5.7 6 9C6 15 4 16.5 4 17L20 17C20 16.5 18 15 18 9ZM10 20.2C10.5 20.8 11.2 21.1 12 21.1C12.8 21.1 13.5 20.8 14 20.2"
        readonly property string pulse:    "M3 12h4l3-8 4 16 3-8h4"
        readonly property string cpu:      "M6 6h12v12H6zM9.5 9.5h5v5h-5zM9 3v3M12 3v3M15 3v3M9 18v3M12 18v3M15 18v3M3 9h3M3 12h3M3 15h3M18 9h3M18 12h3M18 15h3"
        readonly property string barscreen: "M3 5h18v12H3zM6.5 8.5h3M6.5 11h5M8 20.5h8"
        readonly property string clock:    "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 7L12 12L15.5 14"
        readonly property string picture:  "M3 5h18v14H3zM3 16l5-5 4 4 3-3 6 6M15.5 9L15.51 9"
        readonly property string letters:  "M5 6V4h14v2M12 4v16M9 20h6"
        readonly property string gauge:    "M4.2 17A9 9 0 1 1 19.8 17M12 13L16 8"
        readonly property string bars:     "M5 19v-5M10 19V9M15 19V5M20 19v-9"
        readonly property string star:     "M12 3.5L14.6 8.9L20.5 9.7L16.2 13.8L17.3 19.7L12 16.9L6.7 19.7L7.8 13.8L3.5 9.7L9.4 8.9Z"
        readonly property string undo:     "M9 7L4 12L9 17M4 12H15C18 12 20 14 20 17V18"
        readonly property string copy:     "M9 9h11v11H9zM5 15H4V4h11v1"
        readonly property string info:     "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8L12 8.01M12 11L12 16"
        readonly property string right:    "M9 6l6 6-6 6"
        readonly property string up:       "M6 15l6-6 6 6"
        readonly property string left:     "M15 6l-6 6 6 6"
        readonly property string arrow:    "M4 12h15M13 6l6 6-6 6"
        readonly property string arrowBack: "M20 12H5M11 6l-6 6 6 6"
        readonly property string target:     "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8C14.21 8 16 9.79 16 12C16 14.21 14.21 16 12 16C9.79 16 8 14.21 8 12C8 9.79 9.79 8 12 8Z"
        readonly property string gpu:      "M3 7L21 7L21 17L3 17ZM8.5 9.5C9.88 9.5 11 10.62 11 12C11 13.38 9.88 14.5 8.5 14.5C7.12 14.5 6 13.38 6 12C6 10.62 7.12 9.5 8.5 9.5ZM14 10L18 10M14 14L18 14"
        readonly property string cooler:   "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 10C13.1 10 14 10.9 14 12C14 13.1 13.1 14 12 14C10.9 14 10 13.1 10 12C10 10.9 10.9 10 12 10ZM12 6L12 10M18 12L14 12M12 18L12 14M6 12L10 12"
        readonly property string moon:     "M20 14.5C18.9 15 17.8 15.2 16.6 15.2C12.2 15.2 8.7 11.7 8.7 7.3C8.7 6 9 4.9 9.5 3.8C6.2 5 4 8.1 4 11.8C4 16.4 7.6 20 12.2 20C15.8 20 18.9 17.8 20 14.5Z"
        readonly property string bolt:     "M13 3L5 13.5H11L10 21L19 10H13Z"
        readonly property string wind:     "M3 9H14C15.7 9 17 7.7 17 6.2C17 4.8 15.9 4 14.7 4C13.7 4 12.9 4.6 12.6 5.4M3 13H18.5C20 13 21 14.1 21 15.4C21 16.8 20 17.8 18.6 17.8C17.6 17.8 16.8 17.2 16.5 16.3M3 17H11C12.1 17 13 17.8 13 18.8C13 19.9 12.1 20.6 11.1 20.6"
        readonly property string sliders:  "M4 7H13M17 7H20M4 17H7M11 17H20M15 5A2 2 0 1 1 15 9A2 2 0 1 1 15 5M9 15A2 2 0 1 1 9 19A2 2 0 1 1 9 15"
        /* One for each cooling preset, by its name in the fan engine */
        function preset(key) {
            switch(key) {
            case "curve": return "M4 4V20H20M7 16C12 16 12 8 19 8"; case "fixed": return "M4 4V20H20M7 12H19"
            case "quiet": return moon; case "balanced": return gauge; case "performance": return bolt; case "full": return wind
            default: return sliders }
        }
        readonly property string minimize: "M6 12h12"
        readonly property string maximize: "M6 6h12v12H6z"
        readonly property string restore:  "M8 8h10v10H8zM6 16V6h10"
        readonly property string close:    "M6 6l12 12M18 6L6 18"
        readonly property string save:     "M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6"
        readonly property string edit:     "M4 20h4L19 9l-4-4L4 16zM14 6l4 4"
        readonly property string trash:    "M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"
        readonly property string check:    "M5 12l5 5 9-10"
        readonly property string drop:     "M12 3C12 3 6 10 6 14C6 17.31 8.69 20 12 20C15.31 20 18 17.31 18 14C18 10 12 3 12 3Z"
        readonly property string screen:   "M3 5h18v12H3zM8 21h8M12 17v4"
        readonly property string temp:     "M14 14.76V5a2 2 0 0 0-4 0v9.76a4 4 0 1 0 4 0zM12 9v7"
        readonly property string board:    "M4 4h16v16H4zM8 8h4v4H8zM15 8h1M15 12h1M8 16h8"
        readonly property string ram:      "M3 8h18v8H3zM7 8v8M11 8v8M15 8v8M5 16v2M19 16v2"
        readonly property string keyboard: "M3 7h18v10H3zM6 10h1M9 10h1M12 10h1M15 10h1M18 10h0M7 14h10"
        readonly property string mouse:    "M12 3C15.31 3 18 5.69 18 9L18 15C18 18.31 15.31 21 12 21C8.69 21 6 18.31 6 15L6 9C6 5.69 8.69 3 12 3ZM12 7L12 10"
        readonly property string strip:    "M3 15c3-6 6-6 9 0s6 6 9 0M6 12h.01M12 15h.01M18 12h.01"
        readonly property string headset:  "M4 15L4 12C4 7.58 7.58 4 12 4C16.42 4 20 7.58 20 12L20 15M4 15L7 15L7 20L4 20ZM17 15L20 15L20 20L17 20Z"
        readonly property string other:    "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8L12 8.01M12 11L12 16"
        function device(kind) {
            switch(kind) {
            case "board": return board; case "ram": return ram; case "gpu": return gpu
            case "keyboard": return keyboard; case "mouse": return mouse; case "mousemat": return mouse
            case "strip": return strip; case "light": return strip; case "cooler": return cooler
            case "headset": return headset; case "case": return devices
            default: return other }
        }
    }

    Backdrop {
        anchors.fill: parent
        ground: theme.bg0; side: theme.bg1
        accent: theme.accent; accent2: theme.accent2
        sideWidth: sidebar.width
    }

    Sidebar { id: sidebar; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom }
    Header {
        id: header
        anchors.left: sidebar.right; anchors.right: parent.right; anchors.top: parent.top
    }

    /* Rows of tiles or chips stay even everywhere: the most columns, up to what fits, that divide the tiles into equal rows.
       A count with no such split (a prime) falls back to rows as even as can be */
    function evenColumns(count, fit) {
        for(var c = Math.min(count, fit); c > 1; c--)
            if(count % c === 0 && c * 2 > Math.min(count, fit)) return c
        var rows = Math.ceil(count / Math.max(1, fit))
        return Math.max(1, Math.ceil(count / rows))
    }

    /* Space beside and under every page */
    readonly property real pageMargin: width < 960 ? 16 : 24
    readonly property real pageFoot: 18

    /* On very wide windows pages stop growing at this width and sit in
       the middle, so panels keep their shape instead of stretching */
    readonly property real pageMax: 1680

    /* Endless motion runs only while the app is in front */
    readonly property bool inFront: Qt.application.state === Qt.ApplicationActive || app.demo

    /*---------------------------------------------------*\
    | The pages. Each is made once and kept, so going back |
    | to one is instant. Shortly after the start the rest  |
    | are made one after another in spare moments, so a    |
    | first visit is just as quick                         |
    \*---------------------------------------------------*/
    Item {
        id: contentArea
        anchors.left: sidebar.right; anchors.right: parent.right
        anchors.top: header.bottom; anchors.bottom: parent.bottom
        clip: true
        onWidthChanged: root.updateClassicArea()
        onHeightChanged: root.updateClassicArea()
        onXChanged: root.updateClassicArea()

        readonly property var files: ({ "home": "HomePage", "lighting": "LightingPage", "fans": "FansPage", "aio": "AioPage", "screens": "ScreensPage",
                                        "temps": "TempsPage", "devices": "DevicesPage", "devices-detail": "DevicePage", "settings": "SettingsPage" })
        property int ready: 0

        Repeater {
            id: pages
            model: root.qmlPages
            Loader {
                id: holder
                readonly property bool current: root.page === modelData
                property bool visited: false
                onCurrentChanged: if(current) visited = true
                Component.onCompleted: if(current) visited = true
                anchors.fill: parent
                active: visited || (index <= contentArea.ready && modelData !== "devices-detail")
                asynchronous: !current
                source: contentArea.files[modelData] + ".qml"
                visible: opacity > 0
                opacity: current && status === Loader.Ready ? 1 : 0
                Behavior on opacity { enabled: holder.current; NumberAnimation { duration: theme.move; easing.type: Easing.OutCubic } }
            }
        }
        Timer {
            interval: 250; repeat: true
            running: contentArea.ready < root.qmlPages.length - 1
            onTriggered: {
                var last = pages.itemAt(contentArea.ready)
                if(!last || !last.active || last.status !== Loader.Loading) contentArea.ready++
            }
        }
    }

    /* The edge of the window catches the light */
    Surface { visible: app.customFrame && !app.maximized; look: SurfaceArt.Frame; radius: 8 }

    /* Confirmations, near the foot of the window */
    Toasts {
        anchors.horizontalCenter: contentArea.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 28
        z: 50
    }

    Connections {
        target: app
        function onPageRequested(p) {
            /* The app asks for the parts of RGB Lighting by their own names */
            if(p === "looks") { root.openSettings("profiles"); return }
            if(p === "effects" || p === "colour") { root.lightingView = p; p = "lighting" }
            root.page = p
            root.updateClassicArea()
        }
    }

    Repeater {
        model: root.sidePages
        Item { Shortcut { sequence: modelData.page === "settings" ? "Ctrl+," : "Ctrl+" + (index + 1); onActivated: root.go(modelData.page) } }
    }

    /* Live readings, coolers and screens too: quick where they are watched, gentle elsewhere */
    Timer {
        readonly property bool front: Qt.application.state === Qt.ApplicationActive
        readonly property bool watched: ["home", "fans", "aio", "screens", "temps"].indexOf(root.page) >= 0
        interval: watched ? (front ? root.refreshSeconds * 1000 : 5000) : (front ? 3000 : 15000)
        repeat: true
        triggeredOnStart: true
        running: true
        onTriggered: { app.pollFans(); screens.refresh() }
    }

    Component.onCompleted: updateClassicArea()

    /* The lights as they are, kept under a name */
    Sheet {
        id: saveSheet
        title: "Save as a profile"
        subtitle: "Keeps your PC as it is now, one click away in the list at the top."
        property string problem: ""
        /* Fans only when asked to; replacing a profile starts from what that one has */
        property bool withScreens: true
        property bool withFans: false
        readonly property bool fansReady: app.fansEnabled && app.fans.length > 0
        readonly property string replacing: taken ? taken.name : ""
        function suggest() { withScreens = taken ? taken.screens : true; withFans = taken ? taken.fans : false }
        onReplacingChanged: suggest()
        function open() { problem = ""; opacity = 1; Qt.callLater(suggest); var on = app.profiles.find(function(p) { return p.active }); profileName.text = on ? on.name : ""; profileName.forceActiveFocus(); profileName.selectAll() }
        readonly property var taken: app.profiles.find(function(p) { return p.name.toLowerCase() === profileName.text.trim().toLowerCase() }) || null
        function save() { problem = app.saveProfile(profileName.text, screens.any && withScreens, fansReady && withFans); if(problem === "") close() }
        Field { id: profileName; Layout.fillWidth: true; placeholderText: "Name, e.g. Night mode"; Accessible.name: "Profile name"; onAccepted: saveSheet.save() }
        Text { visible: saveSheet.taken !== null && saveSheet.problem === ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: saveSheet.taken ? "Replaces what \u201c" + saveSheet.taken.name + "\u201d has now." : ""; color: theme.text2; font.family: theme.body; font.pixelSize: 13 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            SettingRow { title: "Lights"; text: "Effect, colors and brightness of every device."; Chip { text: "Always" } }
            SettingRow {
                visible: screens.any
                title: "Screens"; text: "What each one shows, its background and brightness."
                Toggle { checked: saveSheet.withScreens; onToggled: (on) => saveSheet.withScreens = on }
            }
            SettingRow {
                divider: false
                title: "Fans"; text: saveSheet.fansReady ? "The preset, and each fan's own setting." : "Only while TrapShack runs your fans."
                Toggle { enabled: saveSheet.fansReady; opacity: enabled ? 1 : 0.4; checked: saveSheet.fansReady && saveSheet.withFans; onToggled: (on) => saveSheet.withFans = on }
            }
        }
        Text { visible: saveSheet.problem !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: saveSheet.problem; color: theme.bad; font.family: theme.body; font.pixelSize: 14 }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: saveSheet.close() }
            Btn { text: saveSheet.taken ? "Replace" : "Save"; variant: "primary"; onClicked: saveSheet.save() }
        }
    }

    /* Once, for everyone: why a keyboard or mouse stopped following along.
       The setup guide, when it shows, sits on top of it */
    Sheet {
        id: peripheralsNote
        objectName: "peripheralsNote"
        title: "Keyboards & mice"
        subtitle: "Keyboards and mice are now off until you turn them on in Devices."
        onClosed: app.setUiSetting("peripherals_note_seen", true)
        Component.onCompleted: if(!app.uiSetting("peripherals_note_seen", false)) open()

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Open Devices"; variant: "ghost"; onClicked: { peripheralsNote.close(); root.go("devices") } }
            Btn { text: "OK"; variant: "primary"; onClicked: peripheralsNote.close() }
        }
    }

    /* First start and the setup guide */
    Welcome { id: welcomeOverlay; objectName: "welcome" }
}
