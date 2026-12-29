import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0
import "Readings.js" as Readings

Item {
    id: root
    property string page: "home"
    readonly property var qmlPages: ["home", "lighting", "fans", "aio", "screens", "temps", "devices", "devices-detail", "profiles", "settings"]

    /* The side bar, in order; Ctrl+1..8 follow it and Ctrl+, opens Settings */
    readonly property var sidePages: [
        { page: "home",     label: "Overview",            icon: icons.home },
        { page: "lighting", label: "RGB Lighting",        icon: icons.colour },
        { page: "fans",     label: "Fan & Pump",          icon: icons.fan },
        { page: "aio",      label: "AIO Display",         icon: icons.screen },
        { page: "screens",  label: "Temperature Display", icon: icons.reading },
        { page: "temps",    label: "Monitoring",          icon: icons.beat },
        { page: "devices",  label: "Devices",             icon: icons.cpu },
        { page: "profiles", label: "Profiles",            icon: icons.layers },
        { page: "settings", label: "Settings",            icon: icons.settings }
    ]

    /* Scanning shows only when it matters: nothing found yet, or a rescan
       you asked for, and only once it has taken longer than a moment.
       The quiet check at every start stays out of sight */
    property bool scanLong: false
    Timer { interval: 700; running: app.scanning; onTriggered: root.scanLong = true; onRunningChanged: if(!running) root.scanLong = false }
    readonly property bool scanShown: app.scanning && scanLong && (app.deviceCount === 0 || app.userScan)

    /*---------------------------------------------------*\
    | The last day of every reading, and the highest each  |
    | has been since the app started. Kept here so they    |
    | survive page changes, and in a file for the next     |
    | start. The service has what was read meanwhile; what |
    | nobody read shows as a gap                           |
    \*---------------------------------------------------*/
    property var history: []            /* as Readings.js has them */
    property int samples: 0             /* how many were read, for what goes along with them */
    property real thinned: 0
    function keepReadings() { app.keepReadings(Readings.write(history)) }
    /* The background service reads along while the app is closed or minimized */
    function fill(text) { history = Readings.filled(history, Readings.read(text, Date.now())) }
    Timer { interval: 1500; running: true; onTriggered: root.fill(app.keptReadings()) }
    Timer { interval: 600000; running: true; repeat: true; onTriggered: root.keepReadings() }
    Connections { target: Qt.application; function onAboutToQuit() { root.keepReadings() } }
    property var highest: ({})          /* reading name -> highest */
    property real lastSample: 0
    property int refreshSeconds: app.uiSetting("refresh_seconds", 1)      /* between readings while you watch them */
    property int historyMinutes: app.uiSetting("history_minutes", 30)     /* how far back the charts look */

    readonly property var caseFans: app.fans.filter(function(f) { return !f.gpu && !f.part })
    readonly property var unnamed: app.fans.filter(function(f) { return f.unnamed })       /* plugs nobody has said what is on */
    readonly property var pumps: app.fans.filter(function(f) { return f.pump })
    readonly property int fanRpm: average(caseFans, "rpm")
    readonly property int fanPercent: average(caseFans, "percent")
    readonly property int pumpRpm: average(pumps, "rpm")
    readonly property int pumpPercent: average(pumps, "percent")
    readonly property real memoryLoad: app.memoryTotal > 0 && app.memoryUsed >= 0 ? app.memoryUsed / app.memoryTotal * 100 : -1
    /* A click elsewhere ends typing, so what was typed goes where it belongs */
    function leaveField() { var at = root.Window.activeFocusItem; if(at && at.cursorPosition !== undefined) at.focus = false }

    /* A stopped fan counts as 0. -1: none of them reports it */
    function average(list, name) {
        var n = 0, sum = 0
        for(var i = 0; i < list.length; i++) if(list[i][name] >= 0) { n++; sum += list[i][name] }
        return n > 0 ? Math.round(sum / n) : -1
    }
    /* The temperatures these fans follow, each once. Fans at a fixed speed follow none */
    function follows(fans) {
        var out = []
        for(var i = 0; i < fans.length; i++) { var s = fans[i].source || "cpu"; if(fans[i].mode !== "fixed" && fans[i].mode !== "auto" && out.indexOf(s) < 0) out.push(s) }
        return out
    }
    /* The one a shared curve is shown for. The liquid has a scale of its own, so a chip goes first */
    function leading(sources) { return sources.find(function(s) { return s !== "liquid" }) || sources[0] || "cpu" }
    function heat(source) { return source === "liquid" ? app.liquidTemp : source === "vrm" ? app.vrmTemp : source === "gpu" ? app.gpuTemp : source === "max" ? Math.max(app.cpuTemp, app.gpuTemp) : app.cpuTemp }
    /* Plain while it is normal, then amber and red by how warm it is */
    function warmth(key, v) { return Readings.HEAT.indexOf(key) >= 0 && v > 0 ? app.heat(key, v) : null }
    function tone(key, v) { var h = warmth(key, v); return h ? h.color : theme.text }
    /* The part a followed temperature comes from */
    function origin(source) { return source !== "max" ? source : app.gpuTemp > app.cpuTemp ? "gpu" : "cpu" }
    /* A reading has one colour in every chart */
    function lineColor(key) { return key === "gpu" || key === "gpuLoad" ? theme.second : key === "liquid" ? theme.third : theme.bright }
    function peak(key, unit) { return highest[key] > 0 ? "Highest " + Math.round(highest[key]) + unit : "" }
    readonly property var temperatureLines: [
        { key: "cpu",    name: "CPU",    color: lineColor("cpu"),    on: true,                value: app.cpuTemp },
        { key: "gpu",    name: "GPU",    color: lineColor("gpu"),    on: true,                value: app.gpuTemp },
        { key: "liquid", name: "Liquid", color: lineColor("liquid"), on: app.liquidTemp > 0,  value: app.liquidTemp }
    ]
    /* Temperatures are °C everywhere inside; these are for the eye */
    property bool fahrenheit: app.uiSetting("fahrenheit", false) === true
    readonly property string degree: fahrenheit ? "°F" : "°C"
    function degrees(c) { return fahrenheit ? c * 1.8 + 32 : c }
    function celsius(v) { return fahrenheit ? (v - 32) / 1.8 : v }
    function shown(v) { return v > 0 ? String(Math.round(degrees(v))) : "--" }
    /* Any reading, by its name */
    function figure(key, v) { return Readings.HEAT.indexOf(key) >= 0 ? shown(v) : speed(v) }
    property bool everySensor: false    /* Monitoring shows the list of them, not the charts */
    function watts(v) { return v > 0 ? Math.round(v) + " W" : "" }
    function speed(v) { return v >= 0 ? String(Math.round(v)).replace(/\B(?=(\d{3})+$)/g, ",") : "--" }       /* 0 is a fan standing still */
    function real(key, v) { return Readings.real(key, v) }
    /* The time a chart shows, in words */
    function stretch(minutes) { return minutes === 60 ? "1 Hour" : minutes > 60 ? minutes / 60 + " Hours" : minutes + " Minutes" }
    readonly property string lately: "Last " + (historyMinutes === 60 ? "Hour" : stretch(historyMinutes))
    /* What each cooling preset is called, by its name in the fan engine */
    readonly property var presetNames: ({ quiet: "Silent", balanced: "Balanced", performance: "Performance", full: "Full Speed", custom: "Custom" })

    Connections {
        target: app
        function onDayArrived(readings) { root.fill(readings) }
        function onFansChanged() {
            var now = Date.now()
            if(now - root.lastSample < root.refreshSeconds * 1000 - 100) return
            if(now - root.lastSample > 45000) app.askDay()
            root.lastSample = now
            var sample = { t: now, cpu: app.cpuTemp, gpu: app.gpuTemp, liquid: app.liquidTemp, vrm: app.vrmTemp, cpuLoad: app.cpuLoad, gpuLoad: app.gpuLoad,
                           memory: root.memoryLoad, fans: root.fanRpm, pump: root.pumpRpm }
            var h = root.history.slice()
            h.push(sample)
            /* Once a minute, and when the PC's clock was set back */
            if(now - root.thinned > 60000 || now < root.thinned) { h = Readings.thin(h, now); root.thinned = now }
            root.history = h
            root.samples++
            var top = Object.assign({}, root.highest)
            function keep(name, v) { if(v > 0 && !(top[name] >= v)) top[name] = v }
            for(var key in sample) if(key !== "t") keep(key, sample[key])
            for(var i = 0; i < app.fans.length; i++) keep("fan:" + app.fans[i].id, app.fans[i].rpm)
            root.highest = top
        }
    }

    /* Over the last minutes: chart points, and the lowest, highest and average */
    function series(key, minutes, lo, hi, end) { return Readings.series(history, key, minutes, lo, hi, end) }
    function extremes(key, minutes, end) { return Readings.extremes(history, key, minutes, end || Date.now()) }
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
    readonly property bool wet: app.liquidTemp > 0 || screens.cooling        /* there is a liquid to show */
    function answers(c) { return ["ready", "standby", "unknown_firmware"].indexOf(c.state) >= 0 }
    readonly property int silent: screens.coolers.filter(function(c) { return !answers(c) }).length     /* how many need a look */
    /* Whether its page has a way out: another program that holds it can be closed or paused */
    function fixable(c) { return c.state === (c.pump_floor === undefined ? "no_access" : "no_answer") }
    readonly property int connected: aios.length + bars.length + app.devices.length      /* every one the Devices page shows */
    /* One name for each, the same on every page */
    function aioName(key) { return "AIO Display" + (aios.length > 1 ? " " + (aios.findIndex(function(c) { return c.key === key }) + 1) : "") }
    function barName(key) { return "Temperature Display" + (bars.length > 1 ? " " + (bars.findIndex(function(c) { return c.key === key }) + 1) : "") }
    /* A time of day, on the clock Windows is set to */
    readonly property bool halfDays: /a/i.test(Qt.locale().timeFormat(Locale.ShortFormat))
    function clock(t) { return Qt.formatTime(new Date(t), halfDays ? "h:mm:ss AP" : "HH:mm:ss") }
    function hour(t) { return Qt.formatTime(new Date(t), halfDays ? "h:mm AP" : "HH:mm") }
    /* Without its maker's name */
    function plainName(name) { return name.replace(/^((asus|rog|tuf gaming|corsair|nzxt|lian li|turzx|turing)\s+)+/i, "").replace(/ edition$/i, "") }
    function realName(c) { return c.pump_floor === undefined ? c.name.replace(/ screen$/, " Screen") : plainName(c.name) }
    function screenSize(cooler) { 
        if(!cooler.screen) return "Screen"
        return Math.max(cooler.screen.width, cooler.screen.height) + " \u00d7 " + Math.min(cooler.screen.width, cooler.screen.height)
    }
    /* A live face, drawn exactly as the screen shows it. tick asks for a fresh one */
    readonly property var widgetStyles: [ { text: "Number", value: "number" }, { text: "Card with line", value: "card" }, { text: "Card with bar", value: "level" }, { text: "Graph", value: "graph" }, { text: "Ring", value: "ring" }, { text: "Bar", value: "bar" }, { text: "Row", value: "row" }, { text: "Row with bar", value: "meter" }, { text: "No label", value: "plain" } ]
    readonly property var widgetFonts: [ { text: "Segoe UI", value: "segoe" }, { text: "Modern", value: "modern" }, { text: "Clean", value: "clean" } ]
    readonly property string readings: app.cpuTemp + "/" + app.gpuTemp + "/" + app.cpuLoad + "/" + app.gpuLoad
    function faceSource(cooler, face, tick, back, held) {
        return "image://screens/face/" + face + "/" + cooler.key + "/" + String(app.accent).substring(1)
             + "/" + (held || readings)
             + "/" + (back || cooler.back || "") + "/" + tick + "/" + (cooler.turn || 0) + cooler.fahrenheit + cooler.clock12 + "/" + screens.revision
    }
    /* What is connected, in words */
    function coolerState(cooler) {
        switch(cooler.state) {
        case "ready":   return { text: "Connected", shade: theme.good }
        case "standby": return { text: "Off here", shade: theme.muted }
        case "unknown_firmware": return { text: "Only watched", shade: theme.muted }
        default:        return { text: "Not answering", shade: theme.warn }
        }
    }

    /* What a screen shows now, in words; empty when that isn't known */
    function onScreen(c) {
        if(c.state !== "ready" || !c.control || !c.screen || !c.screen.available) return ""
        if(c.mode !== "face") return ({ builtin: "Its own display", picture: "Picture", gif: "GIF" })[c.mode] || ""
        var face = screens.faces.find(function(f) { return f.id === c.face })
        return c.face === "custom" ? "Your layout" : face ? face.title : ""
    }
    /* What the lights of a device do, by its place in app.devices */
    function showsLook(index) { return app.targets[index] !== undefined && app.targets[index].included }
    function lightsOf(index) { return !app.isOn ? "Lights off" : showsLook(index) ? app.lookTitle : "Its own colors" }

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

    /* Everything is sized as it was designed, in a window of 1653 x 928, and grows and shrinks with the window
       in small steps. Under the smallest size pages scroll instead */
    readonly property real unit: Math.max(0.76, Math.min(2.2, Math.round(Math.min(width / 1653, height / 928) * 50) / 50))
    function px(v) { return Math.round(v * unit) }

    /* Whether the lights are this ready-made look */
    function plays(look) {
        return app.isOn && app.effect === look.effect && (!look.uses_color || Qt.colorEqual(app.color, look.color)) && (!app.takesSecond || Qt.colorEqual(app.second, look.second))
    }
    /* The pages are about to be put away. True: a layout isn't on its screen yet or a fan change waits for Apply, so they have to stay */
    function beforeRest() {
        keepReadings()
        for(var i = 0; i < pages.count; i++) {
            var it = pages.itemAt(i) ? pages.itemAt(i).item : null
            if(it && it.pending === true) return true
            if(it && it.editRef && (it.editRef.past.length > 0 || it.deskRef.waiting || it.deskRef.pick)) return true
        }
        return false
    }
    function go(p) {
        page = p
        app.openPage(qmlPages.indexOf(p) >= 0 ? "" : p)
        updateClassicArea()
    }
    /* A screen's own page, on that screen: its desk takes it from here */
    property string wantedScreen: ""
    property Item keysHeld: null        /* the pop-up that has the keyboard, see HoldKeys */
    function openScreen(p, key) { wantedScreen = key; go(p) }
    function saveLights() { saveSheet.open() }
    /* A changed profile, saved with what it had. The window opens where part of that can't be saved now */
    function keepProfile(p) {
        if((p.screens && !screens.any) || (p.fans && !saveSheet.fansReady)) { saveLights(); return }
        var problem = app.saveProfile(p.name, p.screens, p.fans)
        if(problem !== "") app.problem(problem)
    }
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
        /* With "Match App to Lighting" on and a scene like Rainbow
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
        /* The second and third line of a chart: orange and white. An accent from orange to green gets sky blue for orange.
           Beside a pale accent, sky blue */
        readonly property color second: !pale && accent.hsvHue > 0.035 && accent.hsvHue < 0.45 ? "#4DB8FF" : "#FFA028"
        readonly property color third:  pale ? "#4DB8FF" : "#ECECEE"
        readonly property bool  pale:   accent.hslLightness > 0.75 || accent.hsvSaturation < 0.25
        /* Grounds, darkest first */
        readonly property color bg0:     "#000000"
        readonly property color bg2:     "#161617"    /* over other things: menus, hints */
        readonly property color text:    "#F5F5F5"
        readonly property color text2:   "#C2C2C6"
        readonly property color soft:    "#E6E6E8"    /* names at rest: a breath under the text */
        readonly property color muted:   "#8E8E94"    /* labels: still 4.5:1 on the panels */
        /* The accent on black: a dark one, such as blue, is raised until it can be seen */
        readonly property color seen:    Qt.tint(accent, Qt.rgba(1, 1, 1, Math.max(0, 0.12 - light(accent)) * 5.2))
        readonly property color bright:  Qt.lighter(seen, 1.09)        /* the same as light: lines, dots, strokes */
        readonly property real  r:       px(10)       /* buttons and inputs */
        readonly property real  rSmall:  px(7)
        readonly property real  rTile:   px(11)       /* cards inside a panel */
        readonly property real  rHero:   px(14)       /* panels */
        /* Status colours: fine, needs a look, problem */
        readonly property color good:    "#16D02E"
        readonly property color warn:    "#E6AC42"
        readonly property color bad:     "#FF4545"
        /* On the accent itself: white, or black where white can't be read */
        readonly property color ink:     light(accent) > 0.183 ? "#0A0A0E" : "#FFFFFF"
        function light(c) { function part(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) } return 0.2126 * part(c.r) + 0.7152 * part(c.g) + 0.0722 * part(c.b) }
        readonly property color hover:   Qt.rgba(1, 1, 1, 0.04)
        readonly property color lift:    Qt.rgba(1, 1, 1, 0.07)
        readonly property color grid:    Qt.rgba(1, 1, 1, 0.13)
        readonly property color line:    "#262627"
        readonly property color lineHi:  "#3C3C3E"
        readonly property color thumb:   "#565659"    /* scroll bars */
        /* Text sizes, smallest first */
        readonly property int   fontTiny:   px(14)
        readonly property int   fontSmall:  px(16)
        readonly property int   fontText:   px(17)
        readonly property int   fontLarge:  px(18)
        readonly property int   fontHead:   px(22)    /* the name of a panel */
        readonly property int   fontValue:  px(25)
        readonly property int   fontFigure: px(32)
        readonly property int   fontTitle:  px(38)    /* the name of the page */
        /* Space between panels */
        readonly property real  gap:     px(16)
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
        readonly property string home:     "M1.8 11.6L12 2.6L22.2 11.6M4.6 9.4V20.4H9.4V13.6H14.6V20.4H19.4V9.4M17.6 7.4V4.2H18.9V8.5"
        readonly property string effects:  "M12 3l2.2 5.3L20 9l-4.4 3.8L17 19l-5-3-5 3 1.4-6.2L4 9l5.8-.7z"
        readonly property string colour:   "M12 3C6.6 3 2 7 2 12.2C2 17.2 5.6 21 9.4 21C11.6 21 12.4 19.4 12.2 17.6C12 15.6 13 14.2 15.2 14.2H18.6C20.8 14.2 22 13 22 11.2C22 6.4 17.4 3 12 3ZM5.6 12.6L5.61 12.6M7.4 8.9L7.41 8.9M11 6.8L11.01 6.8M15 7L15.01 7M18.4 9.4L18.41 9.4"
        readonly property string layers:   "M12 2.8L21.6 7.6L12 12.4L2.4 7.6ZM2.4 12L12 16.8L21.6 12M2.4 16.4L12 21.2L21.6 16.4"
        readonly property string devices:  "M8 4v3M16 4v3M8 17v3M16 17v3M4 8h3M4 16h3M17 8h3M17 16h3M7 7h10v10H7z"
        readonly property string fan:      "M12 10.2C9.2 9.6 7.2 7.8 7.4 5.2C7.6 2.8 10 1.4 12.6 1.6C15.4 1.8 16.6 4 15.6 6C14.8 7.6 13.4 8.4 13.3 10.4M13.8 12C14.4 9.2 16.2 7.2 18.8 7.4C21.2 7.6 22.6 10 22.4 12.6C22.2 15.4 20 16.6 18 15.6C16.4 14.8 15.6 13.4 13.6 13.3M12 13.8C14.8 14.4 16.8 16.2 16.6 18.8C16.4 21.2 14 22.6 11.4 22.4C8.6 22.2 7.4 20 8.4 18C9.2 16.4 10.6 15.6 10.7 13.6M10.2 12C9.6 14.8 7.8 16.8 5.2 16.6C2.8 16.4 1.4 14 1.6 11.4C1.8 8.6 4 7.4 6 8.4C7.6 9.2 8.4 10.6 10.4 10.7M12 10.2A1.8 1.8 0 1 1 12 13.8A1.8 1.8 0 1 1 12 10.2"
        readonly property string settings: "M12 8.6C13.88 8.6 15.4 10.12 15.4 12C15.4 13.88 13.88 15.4 12 15.4C10.12 15.4 8.6 13.88 8.6 12C8.6 10.12 10.12 8.6 12 8.6ZM10.3 2.9H13.7L14.3 5.5L16.3 6.4L18.6 5L21 7.4L19.6 9.7L20.4 11.6L21.1 13.7L18.9 14.6L18.1 16.4L19.3 18.8L16.9 21.1L14.6 19.7L12.9 20.4L12.2 21.1H10.3L9.7 18.6L7.7 17.7L5.4 19.1L3 16.7L4.4 14.4L3.5 12.4L2.9 10.3L5.5 9.6L6.3 7.6L4.9 5.3L7.3 2.9L9.6 4.3Z"
        readonly property string power:    "M12 3L12 11M6.3 7.3C3.21 10.44 3.24 15.48 6.36 18.58C9.48 21.69 14.52 21.69 17.64 18.58C20.76 15.48 20.79 10.44 17.7 7.3"
        readonly property string chevron:  "M6 9l6 6 6-6"
        readonly property string refresh:  "M20 11C19.96 7.19 17.23 3.93 13.48 3.22C9.73 2.52 6.01 4.56 4.58 8.09C3.15 11.63 4.42 15.68 7.61 17.77C10.8 19.87 15.02 19.42 17.7 16.7M20 4L20 11L13 11"
        readonly property string alert:    "M12 8L12 13M12 16.5L12.01 16.5M10.3 3.9L2.4 18C2.05 18.61 2.04 19.37 2.39 19.99C2.74 20.6 3.39 20.99 4.1 21L19.9 21C20.61 20.99 21.26 20.6 21.61 19.99C21.96 19.37 21.95 18.61 21.6 18L13.7 3.9C13.34 3.31 12.69 2.95 12 2.95C11.31 2.95 10.66 3.31 10.3 3.9Z"
        readonly property string bell:     "M18 9C18 5.7 15.3 3.4 12 3.4C8.7 3.4 6 5.7 6 9C6 15 4 16.5 4 17L20 17C20 16.5 18 15 18 9ZM10 20.2C10.5 20.8 11.2 21.1 12 21.1C12.8 21.1 13.5 20.8 14 20.2"
        readonly property string beat:     "M1.5 12.6H7L10.6 3L14.4 21.4L17.2 9.6L18.8 12.6H22.6"
        readonly property string reading:  "M1.8 3.6H22.2V16.4H1.8ZM12 16.4V20.4M7.6 20.6H16.4M8 13.2V9.6M12 13.2V6.8M16 13.2V8.4"
        readonly property string leaf:     "M20.6 3.4C20.8 10.6 19 17.2 11.4 18.2C8.6 18.6 5.6 17 5.6 13.6C5.6 6.8 13.4 6.2 20.6 3.4ZM3 21C5.4 16 9.4 12 14.6 9.6"
        readonly property string rocket:   "M9.4 14.6C10.6 9 14.8 3.6 21 3C20.4 9.2 15 13.4 9.4 14.6ZM11 9.4L6.2 9.8L3.6 13L8.2 13.4M14.6 13L14.2 17.8L11 20.4L10.6 15.8M4.4 16.4C3.2 17.4 3 19.4 3 21C4.6 21 6.6 20.8 7.6 19.6M15.6 8.4L15.61 8.4"
        readonly property string plus:     "M12 4.5V19.5M4.5 12H19.5"
        readonly property string pulse:    "M3 12h4l3-8 4 16 3-8h4"
        readonly property string cpu:      "M4.8 4.8H19.2V19.2H4.8ZM7.6 1.4V2.6M10.5 1.4V2.6M13.5 1.4V2.6M16.4 1.4V2.6M7.6 21.4V22.6M10.5 21.4V22.6M13.5 21.4V22.6M16.4 21.4V22.6M1.4 7.6H2.6M1.4 10.5H2.6M1.4 13.5H2.6M1.4 16.4H2.6M21.4 7.6H22.6M21.4 10.5H22.6M21.4 13.5H22.6M21.4 16.4H22.6"
        readonly property string barscreen: "M3 5h18v12H3zM6.5 8.5h3M6.5 11h5M8 20.5h8"
        readonly property string clock:    "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 7L12 12L15.5 14"
        readonly property string picture:  "M2 3.8H22V20.2H2ZM2 17L7.6 11L12 15.6L15.6 12.2L22 18M16 7.8A0.9 0.9 0 1 1 16 9.6A0.9 0.9 0 1 1 16 7.8"
        readonly property string letters:  "M5 6V4h14v2M12 4v16M9 20h6"
        readonly property string drive:    "M5 4H19A2 2 0 0 1 21 6V18A2 2 0 0 1 19 20H5A2 2 0 0 1 3 18V6A2 2 0 0 1 5 4ZM3 14H21M7 17H7.1M11 17H17"
        readonly property string gauge:    "M5.4 19.2A10 10 0 1 1 18.6 19.2ZM11.2 14.6L15.6 8.6M4.6 12.4H6M18 12.4H19.4M6.8 7.4L7.8 8.4M12 4.9V6.3"
        readonly property string bars:     "M5 19v-5M10 19V9M15 19V5M20 19v-9"
        readonly property string star:     "M12 3.5L14.6 8.9L20.5 9.7L16.2 13.8L17.3 19.7L12 16.9L6.7 19.7L7.8 13.8L3.5 9.7L9.4 8.9Z"
        readonly property string undo:     "M9 7L4 12L9 17M4 12H15C18 12 20 14 20 17V18"
        readonly property string copy:     "M9 9h11v11H9zM5 15H4V4h11v1"
        readonly property string search:   "M10.5 4A6.5 6.5 0 1 1 10.5 17A6.5 6.5 0 1 1 10.5 4M15.2 15.2L20.5 20.5"
        readonly property string info:     "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8L12 8.01M12 11L12 16"
        readonly property string right:    "M9 6l6 6-6 6"
        readonly property string up:       "M6 15l6-6 6 6"
        readonly property string left:     "M15 6l-6 6 6 6"
        readonly property string arrow:    "M4 12h15M13 6l6 6-6 6"
        readonly property string arrowBack: "M20 12H5M11 6l-6 6 6 6"
        readonly property string target:     "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8C14.21 8 16 9.79 16 12C16 14.21 14.21 16 12 16C9.79 16 8 14.21 8 12C8 9.79 9.79 8 12 8Z"
        readonly property string gpu:      "M2.4 5.6H22.6V18H2.4ZM2.4 18V21.2M1.2 5.6H2.4M8.4 8.8A3 3 0 1 1 8.4 14.8A3 3 0 1 1 8.4 8.8M16.8 8.8A3 3 0 1 1 16.8 14.8A3 3 0 1 1 16.8 8.8M5.4 18V20.2H12V18"
        readonly property string cooler:   "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 10C13.1 10 14 10.9 14 12C14 13.1 13.1 14 12 14C10.9 14 10 13.1 10 12C10 10.9 10.9 10 12 10ZM12 6L12 10M18 12L14 12M12 18L12 14M6 12L10 12"
        readonly property string wind:     "M3 9H14C15.7 9 17 7.7 17 6.2C17 4.8 15.9 4 14.7 4C13.7 4 12.9 4.6 12.6 5.4M3 13H18.5C20 13 21 14.1 21 15.4C21 16.8 20 17.8 18.6 17.8C17.6 17.8 16.8 17.2 16.5 16.3M3 17H11C12.1 17 13 17.8 13 18.8C13 19.9 12.1 20.6 11.1 20.6"
        readonly property string sliders:  "M2.4 5.4H14M18 5.4H21.6M2.4 12H5.4M9.4 12H21.6M2.4 18.6H9.6M13.6 18.6H21.6M16 3.4A2 2 0 1 1 16 7.4A2 2 0 1 1 16 3.4M7.4 10A2 2 0 1 1 7.4 14A2 2 0 1 1 7.4 10M11.6 16.6A2 2 0 1 1 11.6 20.6A2 2 0 1 1 11.6 16.6"
        /* One for each cooling preset, by its name in the fan engine */
        function preset(key) {
            switch(key) {
            case "curve": return "M4 4V20H20M7 16C12 16 12 8 19 8"; case "fixed": return "M4 4V20H20M7 12H19"
            case "quiet": return leaf; case "balanced": return gauge; case "performance": return rocket; case "full": return wind
            default: return sliders }
        }
        readonly property string eye:      "M1.6 12C4 7.4 7.6 5.2 12 5.2C16.4 5.2 20 7.4 22.4 12C20 16.6 16.4 18.8 12 18.8C7.6 18.8 4 16.6 1.6 12ZM12 8.6A3.4 3.4 0 1 1 12 15.4A3.4 3.4 0 1 1 12 8.6"
        readonly property string eyeOff:   "M1.6 12C4 7.4 7.6 5.2 12 5.2C16.4 5.2 20 7.4 22.4 12C20 16.6 16.4 18.8 12 18.8C7.6 18.8 4 16.6 1.6 12ZM4 20L20 4"
        readonly property string grip:     "M9 5.5V5.51M15 5.5V5.51M9 12V12.01M15 12V12.01M9 18.5V18.51M15 18.5V18.51"
        readonly property string menu:     "M3 6H21M3 12H21M3 18H21"
        readonly property string minus:    "M4.5 12H19.5"
        readonly property string plusRound: "M12 2A10 10 0 1 1 12 22A10 10 0 1 1 12 2M12 7.4V16.6M7.4 12H16.6"
        readonly property string play:     "M12 2A10 10 0 1 1 12 22A10 10 0 1 1 12 2M9.8 7.8L16.6 12L9.8 16.2Z"
        readonly property string playPlain: "M6.5 3.6L20 12L6.5 20.4Z"
        readonly property string gif:      "M2 4.4H22V19.6H2ZM9.6 9.8C9 9.2 8.4 9 7.6 9C6 9 5 10.2 5 12C5 13.8 6 15 7.6 15C8.6 15 9.6 14.6 9.6 13.8V12.2H7.8M12.6 9V15M19 9H15.6V15M15.6 12H18.4"
        readonly property string logo:     "M7.2 2.2H16.8A5 5 0 0 1 21.8 7.2V16.8A5 5 0 0 1 16.8 21.8H7.2A5 5 0 0 1 2.2 16.8V7.2A5 5 0 0 1 7.2 2.2ZM12 12C9 11 8.4 8 10 5.6M12 12C11.4 8.8 14 7 16.8 7.6M12 12C14.6 10 17.6 11.4 18.2 14.2M12 12C14.6 14 14 17 11.6 18.6M12 12C10 14.8 6.8 14.8 5.4 12.4"
        readonly property string redo:     "M15 7L20 12L15 17M20 12H9C6 12 4 14 4 17V18"
        readonly property string arrowUp:   "M12 20V4M5.6 10.4L12 4L18.4 10.4"
        readonly property string arrowDown: "M12 4V20M5.6 13.6L12 20L18.4 13.6"
        readonly property string frame:    "M3 3H21V21H3ZM12 3V21M3 12H21"
        readonly property string fit:      "M2.6 8V2.6H8M16 2.6H21.4V8M21.4 16V21.4H16M8 21.4H2.6V16M8.6 8.6H15.4V15.4H8.6Z"
        readonly property string pointer:  "M5 3L19.4 11.4L12.8 13L9.4 19Z"
        readonly property string moveAll:  "M12 2V22M2 12H22M9 5L12 2L15 5M9 19L12 22L15 19M5 9L2 12L5 15M19 9L22 12L19 15"
        readonly property string textLeft:  "M3 5H21M3 9.7H15M3 14.3H21M3 19H12"
        readonly property string textMiddle: "M3 5H21M6 9.7H18M3 14.3H21M7.5 19H16.5"
        readonly property string textRight: "M3 5H21M9 9.7H21M3 14.3H21M12 19H21"
        readonly property string alignLeft:   "M3 3V21M7 8H19M7 16H14"
        readonly property string alignCenter: "M12 3V21M6 8H18M8.5 16H15.5"
        readonly property string alignRight:  "M21 3V21M5 8H17M10 16H17"
        readonly property string alignTop:    "M3 3H21M8 7V19M16 7V14"
        readonly property string alignMiddle: "M3 12H21M8 6V18M16 8.5V15.5"
        readonly property string alignBottom: "M3 21H21M8 5V17M16 10V17"
        readonly property string toFront:  "M4 12L12 4L20 12M8 19L12 15L16 19"
        readonly property string toBack:   "M4 12L12 20L20 12M8 5L12 9L16 5"
        readonly property string minimize: "M6 12h12"
        readonly property string maximize: "M6 6h12v12H6z"
        readonly property string restore:  "M8 8h10v10H8zM6 16V6h10"
        readonly property string close:    "M6 6l12 12M18 6L6 18"
        readonly property string save:     "M4.4 2.8H16.4L21.2 7.4V19.6A1.6 1.6 0 0 1 19.6 21.2H4.4A1.6 1.6 0 0 1 2.8 19.6V4.4A1.6 1.6 0 0 1 4.4 2.8ZM7.6 2.8V7.8H15.4V2.8M6.8 21.2V13.4H17.2V21.2"
        readonly property string edit:     "M4 20h4L19 9l-4-4L4 16zM14 6l4 4"
        readonly property string dropper:  "M14.6 9.4L5.4 18.6L3 21L3.6 17.4L12.6 8.4M11 6.8L17.2 13M13.4 8.2L17 4.6A2.4 2.4 0 0 1 20.4 8L16.8 11.6"
        readonly property string sun:      "M12 7.4A4.6 4.6 0 1 1 12 16.6A4.6 4.6 0 1 1 12 7.4ZM12 1.8V4.2M12 19.8V22.2M1.8 12H4.2M19.8 12H22.2M4.8 4.8L6.5 6.5M17.5 17.5L19.2 19.2M4.8 19.2L6.5 17.5M17.5 6.5L19.2 4.8"
        readonly property string folder:   "M2.4 19.6V5A1.4 1.4 0 0 1 3.8 3.6H9L11.4 6.4H20.2A1.4 1.4 0 0 1 21.6 7.8V19.6ZM2.4 10.4H21.6"
        readonly property string game:     "M7.4 6.6H16.6A5 5 0 0 1 21.5 10.8L22.3 15.6A2.6 2.6 0 0 1 17.7 17.6L15.6 14.8H8.4L6.3 17.6A2.6 2.6 0 0 1 1.7 15.6L2.5 10.8A5 5 0 0 1 7.4 6.6ZM8.2 8.9V12.3M6.5 10.6H9.9M14.6 11.6V11.61M17 9.7V9.71"
        readonly property string share:    "M12 15V3M7.6 7.2L12 2.8L16.4 7.2M4 12.6V20.2H20V12.6"
        readonly property string swap:     "M3 8.4H20M15.6 4L20 8.4L15.6 12.8M21 15.6H4M8.4 11.2L4 15.6L8.4 20"
        readonly property string trash:    "M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"
        readonly property string check:    "M5 12l5 5 9-10"
        readonly property string drop:     "M12 3C12 3 6 10 6 14C6 17.31 8.69 20 12 20C15.31 20 18 17.31 18 14C18 10 12 3 12 3Z"
        readonly property string screen:   "M1.8 3.6H22.2V16.4H1.8ZM12 16.4V20.4M7.6 20.6H16.4"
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

    Rectangle { anchors.fill: parent; color: theme.bg0 }

    Sidebar { id: sidebar; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom }
    Header {
        id: header
        anchors.left: sidebar.right; anchors.right: parent.right; anchors.top: parent.top
    }

    /* Space beside and under every page */
    readonly property real pageMargin: px(14)
    readonly property real pageFoot: px(20)

    /* On very wide windows pages stop growing at this width and sit in
       the middle, so panels keep their shape instead of stretching */
    readonly property real pageMax: px(1680)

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
        anchors.leftMargin: px(6)
        anchors.top: header.bottom; anchors.bottom: parent.bottom
        clip: true
        onWidthChanged: root.updateClassicArea()
        onHeightChanged: root.updateClassicArea()
        onXChanged: root.updateClassicArea()

        readonly property var files: ({ "home": "HomePage", "lighting": "LightingPage", "fans": "FansPage", "aio": "AioPage", "screens": "ScreensPage",
                                        "temps": "TempsPage", "devices": "DevicesPage", "devices-detail": "DevicePage", "profiles": "ProfilesPage", "settings": "SettingsPage" })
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
                /* One at a time: the panels have gaps, and a page fading away would show through them */
                visible: current && status === Loader.Ready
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

    /* Confirmations, at the bottom right, over the buttons a page has there */
    Toasts {
        readonly property Item shown: { for(var i = 0; i < pages.count; i++) if(pages.itemAt(i) && pages.itemAt(i).current) return pages.itemAt(i).item; return null }
        anchors.right: contentArea.right; anchors.rightMargin: px(36)
        anchors.bottom: contentArea.bottom; anchors.bottomMargin: root.pageFoot + px(18) + (shown && shown.footButtons ? shown.footButtons : 0)
        z: 50
    }

    Connections {
        target: app
        function onPageRequested(p) {
            /* The app asks for the parts of RGB Lighting by their own names */
            if(p === "looks") p = "profiles"
            if(p === "effects" || p === "colour") p = "lighting"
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
        onFrontChanged: if(front) restart()
        interval: watched ? (front ? root.refreshSeconds * 1000 : 5000) : (front ? 3000 : 15000)
        repeat: true
        triggeredOnStart: true
        running: true
        /* Under a game nobody sees any of it */
        onTriggered: { app.pollFans(); if(!app.unseen()) screens.refresh() }
    }

    Component.onCompleted: updateClassicArea()

    /* The lights as they are, kept under a name */
    Sheet {
        id: saveSheet
        title: "Save as a Profile"
        subtitle: "Keeps your PC as it is now, one click away in the list at the top."
        property string problem: ""
        /* Fans only when asked to; replacing a profile starts from what that one has */
        property bool withScreens: true
        property bool withFans: false
        readonly property bool fansReady: app.fansEnabled && app.fans.length > 0
        readonly property string replacing: taken ? taken.name : ""
        function suggest() { withScreens = taken ? taken.screens : true; withFans = taken ? taken.fans : false }
        onReplacingChanged: suggest()
        onOpened: { problem = ""; Qt.callLater(suggest); var on = app.profiles.find(function(p) { return p.active }); profileName.text = on ? on.name : ""; profileName.forceActiveFocus(); profileName.selectAll() }
        readonly property var taken: app.profiles.find(function(p) { return p.name.toLowerCase() === profileName.text.trim().toLowerCase() }) || null
        function save() { problem = app.saveProfile(profileName.text, screens.any && withScreens, fansReady && withFans); if(problem === "") close() }
        Field { id: profileName; Layout.fillWidth: true; placeholderText: "Name, e.g. Night mode"; Accessible.name: "Profile name"; onAccepted: saveSheet.save() }
        Text { visible: saveSheet.taken !== null && saveSheet.problem === ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: saveSheet.taken ? "Replaces what \u201c" + saveSheet.taken.name + "\u201d has now." : ""; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontSmall }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            SettingRow { title: "Lighting"; text: "Effect, colors and brightness of every device."; Chip { text: "Always" } }
            SettingRow {
                visible: screens.any
                title: "Screens"; text: "What each one shows, its background and brightness."
                Toggle { checked: saveSheet.withScreens; onToggled: (on) => saveSheet.withScreens = on }
            }
            SettingRow {
                divider: false
                title: "Cooling"; text: saveSheet.fansReady ? "The preset, and each fan's own setting." : "Only while TrapShack runs your fans."
                Toggle { enabled: saveSheet.fansReady; opacity: enabled ? 1 : 0.4; checked: saveSheet.fansReady && saveSheet.withFans; onToggled: (on) => saveSheet.withFans = on }
            }
        }
        Text { visible: saveSheet.problem !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: saveSheet.problem; color: theme.bad; font.family: theme.body; font.pixelSize: theme.fontText }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; variant: "ghost"; onClicked: saveSheet.close() }
            Btn { text: saveSheet.taken ? "Replace" : "Save"; variant: "primary"; onClicked: saveSheet.save() }
        }
    }

    /* Once, for everyone: why a keyboard or mouse stopped following along.
       The setup guide, when it shows, sits on top of it */
    function addDevice() { deviceSheet.open() }
    Sheet {
        id: deviceSheet
        objectName: "deviceSheet"
        title: "Add Device"
        subtitle: "Most devices show up on their own. These need a hand."
        panelWidth: Math.min(root.width - px(80), px(720))

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            SettingRow { title: "Lian Li Wireless"; text: "Pair wireless fans and Strimers to this PC, or unpair them."
                Btn { text: "Pair"; onClicked: { deviceSheet.close(); app.openPairing() } } }
            SettingRow { title: "WLED Lights"; text: "Light strips and panels on your network. Add one by its address if it isn't found."
                Btn { text: "Open"; onClicked: { deviceSheet.close(); app.openSmartLights() } } }
            SettingRow { title: "Other Smart Lights & Controllers"; text: "Philips Hue, Nanoleaf, LIFX, Govee and more, on your network or on a serial port."
                Btn { text: "Set Up"; onClicked: { deviceSheet.close(); app.openAdvanced("network") } } }
            SettingRow { divider: false; title: "Something You Just Plugged In"; text: "Looks for everything again. Your lights may blink while it does."
                Btn { text: app.userScan ? "Looking…" : "Scan Again"; enabled: !app.userScan; onClicked: { deviceSheet.close(); app.rescan() } } }
        }
    }

    Sheet {
        id: peripheralsNote
        objectName: "peripheralsNote"
        title: "Keyboards & Mice"
        subtitle: "Keyboards and mice are now off until you turn them on in Devices."
        onClosed: app.setUiSetting("peripherals_note_seen", true)
        /* For who had them on before. A first start has nothing to tell */
        Component.onCompleted: {
            if(app.uiSetting("peripherals_note_seen", false)) return
            if(app.settings.setupDone === true) open(); else app.setUiSetting("peripherals_note_seen", true)
        }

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
