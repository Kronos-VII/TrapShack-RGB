/* What the charts keep of a day of readings (qt/TrapShackQml/Readings.js) */
const fs = require("fs"), path = require("path"), vm = require("vm")
const kept = {}
vm.runInNewContext(fs.readFileSync(path.join(__dirname, "../../qt/TrapShackQml/Readings.js"), "utf8").replace(".pragma library", ""), kept)

let failed = 0
function check(what, ok, got) { console.log((ok ? "PASS " : "FAIL ") + what + (ok || got === undefined ? "" : "  got " + JSON.stringify(got))); if(!ok) failed++ }
const near = (a, b) => Math.abs(a - b) < 0.01
const MINUTE = 60000, HOUR = 60 * MINUTE, NOW = 1766600000000

/* A day, a reading a second, thinned once a minute as the app does it */
let day = []
for(let s = 86400; s >= 0; s--) {
    day.push({ t: NOW - s * 1000, cpu: s === 40000 ? 97 : 50 + 5 * Math.sin(s / 900), gpu: 60, liquid: 0, fans: s === 50000 ? 0 : 1200 })
    if(s % 60 === 0) day = kept.thin(day, NOW - s * 1000)
}
const span = m => day.filter(s => s.t >= NOW - m * MINUTE)
check("a day stays small", day.length < 2700, day.length)
check("the last minutes are kept as they were read", span(10).length === 601 && span(10).every(s => !s.wide), span(10).length)
check("in order", day.every((s, i) => i === 0 || s.t > day[i - 1].t))
check("goes back a day", NOW - day[0].t > 23.9 * HOUR && NOW - day[0].t <= 24 * HOUR, (NOW - day[0].t) / HOUR)

let ends = kept.extremes(day, "cpu", 1440, NOW)
check("one hot second hours ago is still the highest", ends[1] === 97, ends)
check("the lowest is a real one", near(ends[0], 45), ends)
check("the average counts every reading once", Math.abs(ends[2] - 50) < 0.5, ends)
check("a fan that stood still for a second shows", kept.extremes(day, "fans", 1440, NOW)[0] === 0)
check("a temperature nobody reads has none", !isFinite(kept.extremes(day, "liquid", 1440, NOW)[0]))
check("the hour doesn't know of it", kept.extremes(day, "cpu", 60, NOW)[1] < 56)

for(const m of [5, 60, 360, 1440]) {
    const line = kept.series(day, "cpu", m, 0, 100)
    let ok = line.length > 200 && line.length <= 2 * 245
    for(let i = 0; i < line.length; i += 2) ok = ok && line[i] >= 0 && line[i] <= 1 && line[i + 1] > 0 && (i === 0 || line[i] >= line[i - 2])
    check(m + " minutes: a whole line without breaks", ok, line.length)
}

/* A stretch of the day, looked at closely */
const at = NOW - 40000 * 1000, part = kept.series(day, "cpu", 60, 0, 100, at + 30 * MINUTE)
ends = kept.extremes(day, "cpu", 60, at + 30 * MINUTE)
check("a stretch has its own highest", ends[1] === 97 && kept.extremes(day, "cpu", 60, at - 30 * MINUTE)[1] < 56, ends)
check("and a line from one end to the other", part.length > 100 && part[0] < 0.03 && part[part.length - 2] > 0.95 && part[part.length - 2] <= 1, [part[0], part[part.length - 2]])
check("a stretch asked for stays inside the day", (() => {
    const p = kept.part(day, NOW - 2 * HOUR, NOW - HOUR), late = kept.part(day, NOW - 10 * MINUTE, NOW + HOUR), early = kept.part(day, NOW - 30 * HOUR, NOW - 23 * HOUR)
    return p.end === NOW - HOUR && p.minutes === 60 && late.end === NOW && late.minutes === 10 && early.end - early.minutes * MINUTE >= day[0].t
})())
check("never so short that there is nothing to see", kept.part(day, NOW - 5 * HOUR, NOW - 5 * HOUR + 1000).minutes === 20 && kept.part(day, NOW - 5000, NOW - 4000).minutes === 1)

/* The PC was off for three hours */
const off = day.filter(s => s.t < NOW - 5 * HOUR || s.t > NOW - 2 * HOUR), line = kept.series(off, "cpu", 1440, 0, 100)
let breaks = 0
for(let i = 1; i < line.length; i += 2) if(line[i] < 0) breaks++
check("time the PC was off is one gap", breaks === 1, breaks)
check("nothing is found inside the gap", kept.nearest(off, NOW - 3.5 * HOUR) === null)
const found = kept.nearest(day, NOW - 10 * HOUR)
check("the nearest reading of ten hours ago", found && Math.abs(found.t - (NOW - 10 * HOUR)) <= MINUTE, found)
check("none before the first", kept.nearest(day.slice(-100), NOW - 10 * HOUR) === null)
check("none of nothing", kept.nearest([], NOW) === null && kept.series([], "cpu", 30, 0, 100).length === 0)

/* What the app missed comes from the service, a minute at a time */
let service = []
for(let m = 1439; m >= 0; m--) service.push({ t: NOW - m * MINUTE - 20000, wide: MINUTE, n: 60, cpu: 70, lo: { cpu: 40 }, hi: { cpu: 80 } })
const both = kept.filled(off, service), whole = kept.series(both, "cpu", 1440, 0, 100)
check("the hours the app was closed are filled in", whole.every((y, i) => i % 2 === 0 || y > 0) && kept.nearest(both, NOW - 3.5 * HOUR).cpu === 70)
check("in order, and only there", both.every((s, i) => i === 0 || s.t > both[i - 1].t) && Math.abs(both.length - off.length - 180) <= 2, both.length - off.length)
check("nothing missed, nothing added", kept.filled(day, service).length - day.length <= 1, kept.filled(day, service).length - day.length)
check("the first start has the service's day", kept.filled([], service).length === 1440)

/* The last time you played, as a stretch for the charts */
const played = kept.session(day, NOW - 3 * HOUR, NOW - 2 * HOUR, NOW)
check("a session is a stretch of the charts", played && played.minutes === 60 && played.end === NOW - 2 * HOUR, played)
check("none was played", kept.session(day, 0, 0, NOW) === null)
check("one over a day ago has no readings left", kept.session(day, NOW - 25 * HOUR, NOW - 23 * HOUR, NOW) === null)
check("one without readings is none", kept.session([], NOW - 3 * HOUR, NOW - 2 * HOUR, NOW) === null)
check("how long, in words", kept.lasted(84) === "1 h 24 min" && kept.lasted(60) === "1 h" && kept.lasted(12.4) === "12 min")

/* Written down and read again */
const text = kept.write(day), again = kept.read(text, NOW)
check("a day fits its file", text.length < 1500000, text.length)
check("comes back whole", again.length === day.length && Math.abs(kept.extremes(again, "cpu", 1440, NOW)[1] - 97) < 0.1)
check("only the last day of it", kept.read(text, NOW + 20 * HOUR).every(s => s.t >= NOW - 4 * HOUR) && kept.read(text, NOW + 30 * HOUR).length === 0)
check("readings from after now are left out", kept.read(text, NOW - 2 * HOUR).every(s => s.t <= NOW - 2 * HOUR))
for(const bad of ["", "no", "{}", "[1,null,\"x\",{}]", "[{\"t\":\"now\"}]"]) check("a broken file is no readings: " + bad, kept.read(bad, NOW).length === 0)
const odd = kept.read(JSON.stringify([{ t: NOW - 5000, cpu: "hot", gpu: 60, wide: "x", lo: 3 }, { t: NOW - 9000, cpu: 50 }, { t: NOW - 1000, cpu: 51 }]), NOW)
check("what makes no sense in it is left out", odd.length === 2 && odd[0].cpu === undefined && odd[0].gpu === 60 && odd[0].lo === undefined, odd)

console.log(failed ? "FAILED " + failed : "all readings checks passed")
process.exit(failed ? 1 : 0)
