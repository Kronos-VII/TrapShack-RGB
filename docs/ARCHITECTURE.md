# How TrapShack RGB fits together

TrapShack RGB is not one program. It is a window you look at, plus a few small
helpers that keep your lights and fans going when the window is closed.

## The big picture

```
   WHAT YOU SEE                  WHAT RUNS IN THE BACKGROUND

 +----------------+   lights   +------------------------------+
 |                |----------->|  Background service          |--> RGB devices
 |    The app     |            |                              |
 |  (the window)  |  coolers   |   +----------------------+   |
 |                |----------->|   |  Coolers hub         |------> AIO pump, fan
 |                |            |   +----------------------+   |    and screen
 |                |            |     ^        ^               |
 |                |            |     |        | pictures      |
 |                |            |     |   +---------------+    |
 |                |            |     |   | Screen player |    |  (separate program,
 |                |            |     |   +---------------+    |   only while needed)
 |                |            |   +----------------------+   |
 |                |            |   |  Fan bridge          |------> Corsair and Lian Li
 |                |            |   +----------------------+   |    fans
 |                |            +--------------^---------------+
 |                |                           | "set this fan to 60%"
 |                |   fans     +--------------+---------------+
 |                |----------->|  Fan engine                  |--> motherboard and
 +----------------+            |  (separate program)          |    graphics card fans
                               +------------------------------+
```

The arrows point from the one asking to the one doing.

## The parts

| Part | Its job | Where the code is |
|---|---|---|
| **App** | The window. You can close it and everything keeps running. | `qt/TrapShackUI`, `qt/TrapShackQml` |
| **Background service** | Starts with Windows, owns the lights, and starts the fan engine. The same `TrapShack RGB.exe` as the app, started in a different mode. | `startup/main_Windows.cpp`, `service/` |
| **Fan engine** | Reads temperatures every second or two and decides how fast each fan should go. | `fans/TrapShackFans` (C#) |
| **Fan bridge** | Lets the fan engine reach fans that only the service can talk to: Corsair, Lian Li, and AIO coolers. | `service/TrapShackFanBridge.*`, `RGBController/TrapShackFanRegistry.h` |
| **Coolers hub** | The only thing that talks to AIO coolers and their screens. | `aio/` |
| **Screen player** | Draws live faces and plays GIFs for a cooler's screen. It exits when no screen needs it. | `aio/faces` |

Everything else (the drivers that know how to talk to each RGB device) comes from
the upstream project named in `NOTICE.md` and is refreshed from there every month.

## How they talk

Nothing here is reachable from another computer.

| From | To | How | Who may use it |
|---|---|---|---|
| App | Service (lights) | Local network port 6742, this PC only | Any program on this PC |
| App, service | Fan engine | Pipe `TrapShackFans` | Anyone signed in to this PC |
| Fan engine | Fan bridge | Pipe `TrapShackFanBridge` | Windows itself and administrators |
| App | Coolers hub | Pipe `TrapShackCoolers` | Anyone signed in to this PC |
| Service | Screen player | Two private pipes, created when it starts. The player runs with very few rights, because it opens pictures from anywhere | Only those two |

A *pipe* is a private phone line between two programs on one PC. Each of the three
named lines serves **one caller at a time**; the next caller waits. A caller that goes
silent is dropped, so it cannot block the others (`service/TrapShackPipe.*`).

### The coolers messages

The app sends one line of JSON per request: `list`, `control`, `builtin`, `picture`,
`face` or `gif`. Once a second the service sends the screen player a line of readings
(temperatures, speeds), and the player sends finished pictures back.

## Following one action

**You pick a colour.** The app tells the service over port 6742, and the service writes
it to each device. A saved look is re-applied after sleep and after sign-in.

**A fan speeds up.**

1. The fan engine reads the temperatures.
2. It works out a speed from your curve, then applies the safety limits.
3. Motherboard and graphics card fans: it sets them itself.
4. Corsair, Lian Li and AIO fans: it asks the fan bridge, which asks the right driver.

**You pick a cooler face.** The app tells the coolers hub, which saves the choice. If
the face is live, the service starts the screen player and passes its pictures to the
cooler.

**You want to know whether a cooler's firmware is the newest.** ASUS publishes no list.
Armoury Crate's update service (ROG Live Service) asks ASUS once a day and keeps the
answer in `%ProgramData%\ASUS\ROG Live Service`; TrapShack reads it there and shows when
ASUS was asked. The service can't ask while Armoury Crate is paused, so "Check Now" lets
that one service run (`asus_check` in the coolers hub) while the rest of Armoury Crate
stays paused. It waits two minutes before it goes online. The background service ends the
check when the answer is there, or after five minutes, whether or not the window is open. Without Armoury Crate, TrapShack compares with the
newest version it was made with (`KnownNewest`).

**You update a fan controller's firmware.** TrapShack never writes firmware. Settings,
Device Updates reads the version a controller tells over USB and compares it with the
maker's list (`TrapShackFirmware.*`). To update, the app closes and starts itself as a
small guide (`TrapShackDeviceUpdate.*`, `--device-update`). The guide stops the service,
which hands the fans back first, and waits until its program is gone. Then you run the
maker's own tool. A file, `device-update.ini`, marks an update in progress: until it is
over, opening the app brings up the guide instead of touching the hardware.

ASUS coolers and Lian Li wireless fans are updated by Armoury Crate and L-Connect 3
themselves. The same guide makes room for them: open the app, look for an update, close
it. A cooler that comes back with firmware TrapShack doesn't know is left to Armoury Crate.

## What keeps the hardware safe

- **Minimum speeds.** The fan engine never sets a fan below 20%, a VRM fan below 30% or a
  pump below 50%. A pump nobody can vouch for only runs at 100%.
- **Opt-in.** A pump or VRM fan runs only once its own switch is on, and a motherboard plug
  only once the user said what is on it, since it may be a pump.
- **Too hot.** At 95 °C (CPU), 88 °C (graphics card) or 50 °C (liquid), or when a pump stops,
  everything it runs goes to 100%.
- **No temperature reading.** A motherboard or graphics card fan goes back to the BIOS.
- **Engine stops.** It hands the fans back first. It also watches the service, and hands
  them back if the service disappears.
- **Service stops.** Order matters: fan engine, then fan bridge, then coolers hub, so
  each fan's owner is still there while its fans are handed back.
- **AIO coolers.** Every rule (firmware check, opt-in, minimum speeds, hand-back speeds,
  picture timing) lives in `aio/src/guarded.cpp` and `aio/src/policy.cpp`. Drivers only
  know how to send bytes and cannot skip a rule.
- **A detector that crashes twice or freezes** is skipped from then on
  (`qt/TrapShackUI/TrapShackReliability.*`).

One warning for anyone changing the fan engine: never call LibreHardwareMonitor's
`Computer.Close()`. It shuts a driver shared by every reader and breaks the CPU and
graphics card temperatures.

## Two locks to know about

Programmers only. Both are inside the service:

1. the **fan registry** lock, held while any bridged fan is being read or set;
2. the **coolers hub** lock, held while a cooler is being talked to, but never while a
   picture is being sent: that can take seconds.

Always take them in that order. The hub must never call the registry while holding its
own lock, or the two can deadlock.

## Where settings live

| What | Where |
|---|---|
| The service's settings, fan curves, cooler choices, logs | `service_config`, next to the installed program |
| The app's own settings and saved looks | `%APPDATA%\TrapShack RGB` |

Installing, updating or removing the service copies device settings and saved looks
between the two.

## Keyboards and mice stay off

Keyboards, mice, mousepads, headsets, keypads, game controllers and laptop keyboards are
left alone until they are switched on in Devices. Their detectors do not run, so nothing
is opened and nothing is sent (`qt/TrapShackUI/TrapShackPeripherals.*`).

Which detectors those are is worked out by `upstream/find_peripherals.py`, never by hand.
One it cannot place counts as a keyboard, so it stays off, and is named in the sync report.

## How new device support arrives

Once a month, changes are pulled in from upstream (`upstream/`). Keeping our edits to
upstream's own files tiny is what makes that painless, so new features belong in
TrapShack's own folders.

Windows is watched for devices being plugged in and out, so a device can be detected at
any time, not only at start-up.
