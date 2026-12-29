import QtQuick

/* What is on a screen, as something to change: the widgets of your own
   layout, or those a ready-made one is made of. The first change turns it
   into your own. Nothing reaches the screen before it is applied, and every
   change can be undone */
Item {
    id: editor
    objectName: "layoutEditor"
    property var desk                       /* the ScreenDesk it works for */
    readonly property string key: desk.key
    readonly property bool usable: desk.hasScreen
    readonly property bool own: desk.tab === "face" && desk.face === "custom"
    readonly property bool readyMade: desk.tab === "face" && !own

    property var mine: []                   /* your own layout */
    property string mineBack: "wave"
    readonly property var widgets: own ? mine : readyMade && usable ? screens.faceLayout(key, desk.face).widgets || [] : []
    readonly property string back: own ? mineBack : desk.back
    readonly property bool behind: own && desk.cooler !== null && desk.cooler.behind === true && !desk.bare     /* a picture or GIF lies behind it */
    readonly property int most: 24
    readonly property bool full: widgets.length >= most

    property int chosen: -1
    readonly property var one: chosen >= 0 && chosen < widgets.length ? widgets[chosen] : null
    readonly property var boxes: usable ? screens.widgetBoxes(key, widgets) : []
    onWidgetsChanged: if(chosen >= widgets.length) chosen = -1
    onChosenChanged: nudging = false
    property bool nudging: false            /* moves with the arrow keys, one after the other, are one step back */

    property var past: []                   /* undo */
    property var future: []                 /* redo */
    property bool grid: false               /* widgets move on a grid instead of snapping to each other */
    readonly property int gridStep: 25

    /* Liquid, pump and cooler fan only where something reads them */
    /* The colour a part has when it was given none: a temperature shows how warm it is */
    function usual(widget) {
        var key = { cpu_temp: "cpu", gpu_temp: "gpu", coolant: "liquid" }[widget.kind]
        return widget.kind === "logo" || widget.kind === "wordmark" ? theme.accent : key && root.heat(key) > 0 ? app.heat(key, root.heat(key)).screen : theme.text
    }
    /* The same for its ring or bar. The line of a graph keeps the accent */
    function usualLight(widget) { return widget.colour || (["ring", "bar", "meter"].indexOf(widget.style) >= 0 && usualTip(widget) !== "The usual color" ? usual(widget) : theme.accent) }
    function usualTip(widget) { return ["cpu_temp", "gpu_temp", "coolant"].indexOf(widget.kind) >= 0 ? "Green, amber or red by how warm it is" : "The usual color" }
    readonly property var kinds: screens.widgetKinds.filter(function(k) { return screens.cooling || ["coolant", "pump", "fan"].indexOf(k.kind) < 0 })
    function kindOf(name) { return screens.widgetKinds.find(function(k) { return k.kind === name }) || ({ title: "", ring: false }) }
    readonly property var groups: [
        { name: "Temperature", icon: icons.temp,    kinds: ["cpu_temp", "gpu_temp", "coolant"], add: "level" },
        { name: "Usage",       icon: icons.gauge,   kinds: ["cpu_load", "gpu_load"], add: "ring" },
        { name: "Usage and temperature", icon: icons.cpu, kinds: ["cpu", "gpu"], add: "number" },
        { name: "Fan Speed",   icon: icons.fan,     kinds: ["fan"], add: "number" },
        { name: "Pump Speed",  icon: icons.gauge,   kinds: ["pump"], add: "number" },
        { name: "Clock",       icon: icons.clock,   kinds: ["time", "date"], add: "number" },
        { name: "Text",        icon: icons.letters, kinds: ["text"], add: "number" },
        { name: "Logo",        icon: icons.logo,    kinds: ["wordmark", "logo"], add: "number" }
    ].map(function(g) { return Object.assign({}, g, { kinds: g.kinds.filter(function(k) { return editor.kinds.some(function(x) { return x.kind === k }) }) }) })
     .filter(function(g) { return g.kinds.length > 0 })
    function groupOf(kind) { return groups.find(function(g) { return g.kinds.indexOf(kind) >= 0 }) || null }
    readonly property var group: one ? groupOf(one.kind) : null
    function sensorName(kind) {
        return { cpu_temp: "CPU Temperature", gpu_temp: "GPU Temperature", coolant: "Liquid Temperature", cpu_load: "CPU Usage", gpu_load: "GPU Usage", cpu: "CPU", gpu: "GPU",
                 fan: "Cooler Fan", pump: "Pump", time: "Time", date: "Date", text: "Text", logo: "Emblem", wordmark: "TrapShack RGB" }[kind] || kindOf(kind).title
    }
    /* What a widget is called in a list */
    function nameOf(widget) {
        if(widget.kind === "text") return widget.text || "Custom Text"
        return { cpu_temp: "CPU Temp", gpu_temp: "GPU Temp", coolant: "Liquid Temp", wordmark: "TrapShack RGB Logo", logo: "TrapShack Emblem" }[widget.kind] || sensorName(widget.kind)
    }

    property bool startChosen: false        /* the first widget is chosen to begin with */
    /* After the desk has settled on a screen, not in the middle of it */
    onKeyChanged: Qt.callLater(load)
    Component.onDestruction: if(key !== "") screens.keepLayout(key)
    function load() {
        chosen = -1; past = []; future = []
        if(!usable) return
        var was = screens.layout(key)
        var start = was.widgets && was.widgets.length > 0 ? was : screens.templates(key)[0]
        mine = start.widgets
        mineBack = start.back || "wave"
        if(start !== was) send()
        if(startChosen && widgets.length > 0) chosen = 0
    }
    /* Into the preview */
    function send() { screens.drawLayout(key, { widgets: mine, back: mineBack, bare: desk.bare }) }

    function now() { return { mine: mine, mineBack: mineBack, want: desk.want, wantFace: desk.wantFace, wantBack: desk.wantBack, bare: desk.bare } }
    function remember() { past = past.concat([now()]).slice(-50); future = []; nudging = false }
    function restore(was) {
        mine = was.mine; mineBack = was.mineBack; nudging = false
        desk.want = was.want; desk.wantFace = was.wantFace; desk.wantBack = was.wantBack; desk.bare = was.bare
        send()
    }
    function undo() {
        if(past.length === 0) return
        var was = past[past.length - 1]
        future = future.concat([now()])
        past = past.slice(0, -1)
        restore(was)
    }
    function redo() {
        if(future.length === 0) return
        var next = future[future.length - 1]
        past = past.concat([now()])
        future = future.slice(0, -1)
        restore(next)
    }
    /* Back to what the screen has, or to how it was before anything was touched */
    function reset() {
        if(past.length > 0) restore(past[0])
        past = []; future = []
        chosen = -1
        desk.settled()
        var there = own && desk.cooler.layout
        if(there && there.widgets && there.widgets.length > 0) { mine = there.widgets; mineBack = there.back || "wave" }
        send()
    }

    /* Everything that changes something starts here */
    function begin() {
        remember()
        if(own) return
        if(readyMade) { adopt(); desk.bare = desk.cooler.behind === true }
        desk.look("face", "custom")
    }
    function adopt() { var parts = widgets, under = back; mine = parts; mineBack = under }
    Connections {
        target: editor.desk
        function onLayBehind() {
            if((desk.want || desk.mode) !== "face" || !editor.readyMade || editor.widgets.length === 0) return
            editor.remember()
            editor.adopt()
            editor.send()
        }
    }
    function setWidgets(list) { mine = list; send() }
    function put(widget) { setWidgets(mine.map(function(w, i) { return i === chosen ? widget : w })) }
    function set(changes) { if(!one) return; if(!own) begin(); put(Object.assign({}, one, changes)) }
    function change(changes) { if(one) { begin(); set(changes) } }
    /* An empty value takes the setting away: then it is as usual */
    function style(name, value) {
        if(!one) return
        begin()
        var widget = Object.assign({}, one)
        if(value === "" || value === false) delete widget[name]; else widget[name] = value
        put(widget)
    }
    function write(words) {
        var widget = Object.assign({}, one)
        if(words === "") delete widget.text; else widget.text = words
        put(widget)
    }
    function add(kind, look, words) {
        if(full) return
        begin()
        var small = { date: 12, logo: 50, wordmark: 40 }[kind] || { ring: 60, card: 62, level: 60, graph: 50, row: 28, meter: 18 }[look] || 24
        var widget = { kind: kind, style: look || "number", x: 500, y: 500, size: small }
        if(words) widget.text = words
        Object.assign(widget, roomFor(widget))
        var list = mine.concat([widget])
        chosen = -1
        setWidgets(list)
        chosen = list.length - 1
    }
    /* Where it covers nothing: one of nine places, the middle first, then anywhere, then a little smaller.
       On a full screen the one of the nine where it covers the least, at its own size */
    function roomFor(widget) {
        var best = null, least = Infinity, there = boxes.filter(function(b, i) { return !mine[i].hidden })
        var shares = [1, 0.8, 0.6]
        for(var s = 0; s < shares.length; s++) {
            var size = Math.max(5, Math.round(widget.size * shares[s])), sized = Object.assign({}, widget, { size: size })
            var spots = [4, 1, 7, 3, 5, 0, 2, 6, 8].map(function(n) { return screens.place(key, sized, n % 3, Math.floor(n / 3)) })
            var box = screens.widgetBoxes(key, [sized])[0], from = spots[5], to = spots[8], steps = 12
            for(var n = 0; n <= steps * steps + 2 * steps; n++)
                spots.push({ x: Math.round(from.x + (to.x - from.x) * (n % (steps + 1)) / steps), y: Math.round(from.y + (to.y - from.y) * Math.floor(n / (steps + 1)) / steps) })
            for(n = 0; n < spots.length; n++) {
                var west = box.x + spots[n].x - sized.x, north = box.y + spots[n].y - sized.y, covered = 0
                for(var i = 0; i < there.length; i++) {
                    var b = there[i]
                    covered += Math.max(0, Math.min(west + box.w, b.x + b.w) - Math.max(west, b.x)) * Math.max(0, Math.min(north + box.h, b.y + b.h) - Math.max(north, b.y))
                }
                if(covered === 0) return { x: spots[n].x, y: spots[n].y, size: size }
                if(s === 0 && n < 9 && covered < least) { least = covered; best = spots[n] }
            }
        }
        return best
    }
    function copy() {
        if(!one || full) return
        begin()
        var list = mine.concat([Object.assign({}, one, { x: Math.min(1000, one.x + 30), y: Math.min(1000, one.y + 60) })])
        setWidgets(list)
        chosen = list.length - 1
    }
    function remove() {
        if(!one) return
        begin()
        var gone = chosen
        chosen = -1
        setWidgets(mine.filter(function(w, i) { return i !== gone }))
    }
    /* What is last lies on top */
    function moveTo(from, to) {
        to = Math.max(0, Math.min(widgets.length - 1, to))
        if(from < 0 || from === to) return
        begin()
        var list = mine.slice()
        list.splice(to, 0, list.splice(from, 1)[0])
        setWidgets(list)
        chosen = to
    }
    /* Larger or smaller by one of its handles, times what it was when the drag began. The side
       across from the handle stays where it is. across and down: -1, 0 or 1 */
    function stretch(was, box, across, down, times) {
        if(!one) return
        var size = Math.max(5, Math.min(100, Math.round(was.size * times))), grown = size / was.size - 1
        set({ size: size, x: Math.max(0, Math.min(1000, Math.round(was.x + across * grown * box.w / 2))), y: Math.max(0, Math.min(1000, Math.round(was.y + down * grown * box.h / 2))) })
    }
    function toggleHidden(index) {
        begin()
        setWidgets(mine.map(function(w, i) {
            if(i !== index) return w
            var widget = Object.assign({}, w)
            if(widget.hidden) delete widget.hidden; else widget.hidden = true
            return widget
        }))
    }
    function nudge(dx, dy) {
        if(!one) return
        if(!nudging) begin()
        nudging = true
        set({ x: Math.max(0, Math.min(1000, one.x + dx)), y: Math.max(0, Math.min(1000, one.y + dy)) })
    }
    /* To an edge or the middle, along one direction. -1: stays where it is */
    function align(column, row) {
        if(!one) return
        var at = screens.place(key, one, Math.max(0, column), Math.max(0, row))
        change(column < 0 ? { y: at.y } : row < 0 ? { x: at.x } : at)
    }
    /* As large as the screen lets it be */
    function fill() {
        var box = boxes[chosen]
        if(!one || !box || box.w <= 0 || box.h <= 0) return
        change({ x: 500, y: 500, size: Math.max(5, Math.min(100, Math.floor(one.size * Math.min(940 / box.w, 940 / box.h)))) })
    }
    function turnInto(kind) { if(one && kind !== one.kind) change({ kind: kind, style: kindOf(kind).ring ? one.style || "number" : "number" }) }
    function setBack(name) {
        if(readyMade) { remember(); desk.wantBack = name; return }
        begin()
        mineBack = name
        desk.bare = desk.cooler.behind === true
        send()
    }
    /* The picture or GIF behind it goes, once applied */
    function takeBehind() { setBack(mineBack) }
    function startFrom(template) {
        begin()
        chosen = -1
        mineBack = template.back || "wave"
        setWidgets(template.widgets)
        if(startChosen && widgets.length > 0) chosen = 0
    }
}
