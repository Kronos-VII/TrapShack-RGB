.pragma library

/* A day of readings for the charts. One is { t, cpu, gpu, ... }. The last
   quarter of an hour stays as it was read, the last hour is kept every 15
   seconds and the rest every minute. One that stands for several has how
   many (n), how long (wide, ms), and the lowest and highest of each (lo, hi) */

var KEYS = ["cpu", "gpu", "liquid", "vrm", "cpuLoad", "gpuLoad", "memory", "fans", "pump"]
var HEAT = ["cpu", "gpu", "liquid", "vrm"]
var MINUTE = 60000, DAY = 1440 * MINUTE

/* A reading of 0 is real for loads and speeds, and none at all for temperatures */
function real(key, v) { return v > 0 || (v === 0 && HEAT.indexOf(key) < 0) }

/* Further apart than this, nothing was read in between */
function reach(sample) { return sample.wide >= MINUTE ? 150000 : 45000 }

function merged(group, wide) {
    if(group.length === 1) return Object.assign({}, group[0], { wide: wide })
    var out = { t: group[group.length - 1].t, n: 0, wide: wide, lo: {}, hi: {} }
    group.forEach(function(s) { out.n += s.n || 1 })
    KEYS.forEach(function(key) {
        var ends = extremes(group, key, Infinity, 0)
        out[key] = ends[0] > ends[1] ? -1 : ends[2]
        if(ends[0] < ends[1]) { out.lo[key] = ends[0]; out.hi[key] = ends[1] }
    })
    return out
}

/* Only whole stretches are put together, so none is done twice */
function gathered(list, before, wide) {
    var out = [], group = [], end = Math.floor(before / wide) * wide, slot = 0
    function close() { if(group.length > 0) out.push(merged(group, wide)); group = [] }
    for(var i = 0; i < list.length; i++) {
        var s = list[i]
        if(s.t >= end || s.wide >= wide) { close(); out.push(s); continue }
        if(Math.floor(s.t / wide) !== slot) { close(); slot = Math.floor(s.t / wide) }
        group.push(s)
    }
    close()
    return out
}
function thin(list, now) {
    var day = list.filter(function(s) { return s.t >= now - DAY && s.t <= now })
    return gathered(gathered(day, now - 15 * MINUTE, 15000), now - 60 * MINUTE, MINUTE)
}

/* The first one from this time on; as many as there are when none is */
function firstFrom(list, t) {
    var lo = 0, hi = list.length
    while(lo < hi) { var mid = (lo + hi) >> 1; if(list[mid].t < t) lo = mid + 1; else hi = mid }
    return lo
}

/* The lowest, highest and average over the last minutes; the lowest is the greater when there is none */
function extremes(list, key, minutes, now) {
    var lo = Infinity, hi = -Infinity, sum = 0, n = 0
    for(var i = minutes === Infinity ? 0 : firstFrom(list, now - minutes * MINUTE); i < list.length; i++) {
        var s = list[i], v = s[key]
        if(minutes !== Infinity && s.t > now) break
        if(!real(key, v)) continue
        var many = s.n || 1, least = s.lo ? s.lo[key] : undefined, most = s.hi ? s.hi[key] : undefined
        lo = Math.min(lo, least === undefined ? v : least); hi = Math.max(hi, most === undefined ? v : most)
        sum += v * many; n += many
    }
    return [lo, hi, sum / n]
}

/* The stretch between two times, as a chart takes it. None: nothing was read then, or it is over a day ago */
function session(list, from, to, now) {
    if(!(from > 0) || !(to > from) || from < now - DAY || to > now) return null
    var part = { minutes: (to - from) / MINUTE, end: to }
    return ["cpu", "gpu"].some(function(key) { return Number.isFinite(extremes(list, key, part.minutes, to)[1]) && extremes(list, key, part.minutes, to)[1] > 0 }) ? part : null
}
function lasted(minutes) {
    var m = Math.round(minutes), h = Math.floor(m / 60)
    return h === 0 ? m + " min" : h + " h" + (m % 60 > 0 ? " " + m % 60 + " min" : "")
}

/* Chart points (x, y, x, y ... from 0 to 1), thinned to what a chart can
   show. Temperatures of 0 and breaks in the readings are gaps. Up to the last
   reading, or to the time given */
function series(list, key, minutes, lo, hi, end) {
    var out = []
    if(list.length < 2) return out
    var now = end || list[list.length - 1].t, span = minutes * MINUTE, wide = span / 240, sum = 0, n = 0, slot = -1, t = 0
    function close() { if(slot >= 0) out.push(1 - (now - t) / span, n > 0 ? Math.max(0, Math.min(1, (sum / n - lo) / (hi - lo))) : -1); sum = 0; n = 0 }
    for(var i = firstFrom(list, now - span); i < list.length; i++) {
        var s = list[i], at = Math.floor(s.t / wide), v = s[key]
        if(s.t > now) break
        var gap = slot >= 0 && s.t - t > Math.max(reach(s), reach(list[i - 1]))
        if(at !== slot || gap) { close(); if(gap) out.push(1 - (now - s.t) / span, -1); slot = at }
        t = s.t
        if(real(key, v)) { sum += v * (s.n || 1); n += s.n || 1 }
    }
    close()
    return out
}

/* A stretch picked on a chart: { minutes, end }. No shorter than there is something to see in, and inside the day */
function part(list, from, to) {
    var last = list[list.length - 1].t, first = list[0].t
    var least = (last - to > 60 * MINUTE ? 20 : last - to > 15 * MINUTE ? 5 : 1) * MINUTE
    if(to - from < least) { var middle = (from + to) / 2; from = middle - least / 2; to = middle + least / 2 }
    if(from < first) { to = Math.max(to, first + least); from = first }
    if(to > last) { from = Math.max(first, Math.min(from, last - least)); to = last }
    return { minutes: (to - from) / MINUTE, end: to }
}

/* The one closest to a time; none in a break or before the first */
function nearest(list, t) {
    if(list.length === 0) return null
    var i = Math.min(list.length - 1, firstFrom(list, t))
    if(i > 0 && t - list[i - 1].t < list[i].t - t) i--
    return Math.abs(list[i].t - t) > reach(list[i]) ? null : list[i]
}

/* With another list's readings where this one has none: both are of the same PC */
function filled(list, other) {
    var more = other.filter(function(s) { return !nearest(list, s.t) || Math.abs(nearest(list, s.t).t - s.t) > 45000 })
    return more.length === 0 ? list : list.concat(more).sort(function(a, b) { return a.t - b.t })
}

/* As text to keep, and back. What can't be a reading is left out */
function write(list) { return JSON.stringify(list, function(key, v) { return typeof v === "number" && v % 1 !== 0 ? Math.round(v * 10) / 10 : v }) }
function read(text, now) {
    var list
    try { list = JSON.parse(text) } catch(e) { return [] }
    if(!Array.isArray(list)) return []
    function numbers(from) {
        var out = {}
        KEYS.forEach(function(key) { if(from && Number.isFinite(from[key])) out[key] = from[key] })
        return out
    }
    var last = 0, out = []
    list.forEach(function(s) {
        if(!s || !Number.isFinite(s.t) || s.t <= last || s.t < now - DAY || s.t > now) return
        last = s.t
        var sample = numbers(s)
        sample.t = s.t
        if(s.wide === 15000 || s.wide === MINUTE) sample.wide = s.wide
        if(s.n > 1 && Number.isFinite(s.n)) { sample.n = s.n; sample.lo = numbers(s.lo); sample.hi = numbers(s.hi) }
        out.push(sample)
    })
    return out
}
