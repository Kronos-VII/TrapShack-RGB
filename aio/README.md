# AIO coolers and temperature screens

Everything TrapShack RGB does with AIO coolers and their screens lives in this folder, away from the device drivers, so the monthly upstream merge never touches it.

## How it fits together

| Folder | What is in it |
|---|---|
| `include/aio`, `src` | The core, with no dependencies. Device models, the driver interfaces, the guarded wrappers that hold every safety rule, image fitting, and the Ryujin III protocol and driver |
| `service` | `TrapShackCoolerHub`: runs inside the background service and is the only owner of each cooler. `TrapShackCoolers` (Windows) finds the coolers, serves the app over `\\.\pipe\TrapShackCoolers`, and starts the screen player only when a screen needs it |
| `windows` | The real transports: HID through hidapi, and the screens' WinUSB bulk pipes (adapted from killryujin, MIT). JPEG pictures, made by Windows |
| `faces` | Live faces drawn with QPainter, and `TrapShackRGB.exe --screen-player`, the small process that draws faces and plays GIFs |
| `ui` | What the app's AIO Display and Temperature Display pages talk to, plus the previews it shows |
| `tests` | Exact-byte tests against fake coolers, run with the address and undefined-behaviour sanitizers (`tests/run_tests.sh`) |

## Safety rules (only in `guarded.cpp` and `policy.cpp`, never in a driver)

- Nothing is written until the cooler reports a firmware its model trusts (`AURJ…` for the Ryujin III). A cooler that stops answering loses that trust until it answers again.
- Experimental devices accept no writes until the user switches on control of that device on its own page.
- The pump never goes below its floor (20 %; the fan engine keeps it at 50 % or more), and the VRM fan in the block never below the speed it reliably spins at (30 %).
- A cooler TrapShack never wrote to is never touched when control ends. One it did drive is handed back to a level set by the liquid temperature: pump 60 % and fan 35 % up to 35 °C, rising to 100 % at 45 °C, and pump 100 % / fan 60 % without a reading. The level follows the liquid while the service runs. When the service stops, it uses the liquid temperature plus 5 °C, and the next start carries on from there if the cooler still runs at that level. With control off, a cooler another program sets is let go of.
- Frames that come faster than a screen takes them are dropped before any work is done on them. A screen keeps its last frame by itself; once a second the service asks the Ryujin whether it still does, and sends it again only if not.
- A screen that only one program can have open (the Turzx) is opened only while its switch is on, and closed when it goes off. A slow screen is sent to from a thread of its own.
- Flash writes (not used yet) need a fresh confirmation, valid for 30 s and used once. They are never retried, and a failure locks flash until the user unlocks it.

## Devices

| Device | USB id | State |
|---|---|---|
| ASUS ROG Ryujin III White Edition | `0B05:1ADA` | Experimental |
| ASUS ROG Ryujin III Extreme | `0B05:1BCB` | Experimental |
| ASUS ROG Ryujin III 360 | `0B05:1AA2` | Experimental |
| ASUS ROG Ryujin III EVA | `0B05:1ADE` | Experimental |
| Turzx 8.8" screen (hardware revision 1.x) | `1CBE:0088` | Experimental |

**What has run on real hardware:** one Ryujin III 360 (firmware AURJ2-S750-0108): readings, pump and fan speeds, and how its live screen takes frames. Everything after that (presets, GIF timing, turning, brightness) and the whole Turzx driver have only run against fake devices.

What the Ryujin III driver does: reads liquid temperature, pump and fan speed and duty; sets pump and fan duty; shows live frames (pictures, faces, GIFs) on the 320 x 240 screen; and switches back to the built-in display. Storing a GIF in the cooler's own flash is not done. It is the one operation known to wedge the cooler ("flash slot not ready", fixed only by a 30 s power drain), so it waits until the live screen has been checked on real hardware.

What a screen can do, on any device: a layout of your own (usage, temperatures, liquid, pump, fan, clock, date and text, placed where you like, with a picture or GIF behind it if you want one), live faces (system temperatures, CPU, graphics card, liquid and pump, clock) in °C or °F with a 12 or 24 hour clock, pictures, and GIFs. A picture or GIF of any size is made to fit first: you place and zoom it in the preview, and a GIF is turned into frames of exactly the screen's size, no more of them than the screen can show. Nothing changes on a screen until "Show on screen". It can be turned in quarter turns and dimmed to 20 %; both are done to the picture, as the Ryujin's own backlight command ends live mode. It goes dark when the PC shuts down or sleeps, unless that is switched off for it, and comes back with the PC. A Ryujin III shows a display of its own whenever the PC is off; that setting in the cooler is switched off too, and put back when the user no longer wants this or gives up control.

What the Turzx driver does: wraps each command in DES-CBC and sends frames as JPEG, at most twelve a second, each under 1 MB. It writes nothing to the screen's storage or saved settings. The screen has no command that brings its own display back, so it goes black when switched off here. Its faces show the liquid, pump and fan of the cooler next to it.

Protocol sources: [killryujin](https://github.com/kuroame-dev/killryujin) (MIT) for the screen and the WinUSB pipe, and the status and duty layout documented by [liquidctl](https://github.com/liquidctl/liquidctl) (GPL-3.0, facts only, no code). The Turzx commands are documented by [turing-smart-screen-python](https://github.com/mathoudebine/turing-smart-screen-python) (GPL-3.0, facts only, no code).

## Still to check on real hardware

1. The cooler answers while Armoury Crate is paused, the readings match Armoury Crate's, and Armoury Crate comes back when control is switched off.
2. The pump and the VRM fan follow Fan & Pump once each is switched on, and the 20 % and 30 % floors are sensible.
3. A picture stays on the screen for minutes.
4. Live faces update every second, GIFs play smoothly, and turning and brightness do what they say.
5. Switching control off puts the screen back to its own display, and leaves the pump at the hand-back level.
6. Restarting the service brings the chosen picture or face back by itself.
7. A layout of your own shows the same on the screen as in the app, also with a GIF behind it, and follows a change within a second.
8. The Turzx shows a face the right way up at 90°, plays a GIF, keeps a picture up without being sent it again, goes black when switched off, and its own app can use it then.

Only after these pass does a model move from Experimental to Verified.

## Adding a device

1. Register its `DeviceModel`: USB id, screen and cooling spec, firmware prefix, HID interface, `Support::Experimental`.
2. Implement the driver interfaces in one file, with its protocol as pure functions covered by exact-byte tests. Use only protocol facts that are written down somewhere; never guess bytes.
3. Ship it as Experimental. Change it to Verified only after a hardware report.

Drivers contain no policy. If a driver needs a rule, the rule belongs in `guarded.cpp`.

## License

GPL-2.0-or-later, like the rest of TrapShack RGB. `windows/WinUsbBulk.cpp` is adapted from killryujin (MIT); its licence is in `windows/LICENSE-killryujin.txt`.
