# AIO coolers and temperature screens

Everything TrapShack RGB does with AIO coolers and their screens lives in this folder, away from the OpenRGB code, so the monthly upstream merge never touches it.

## How it fits together

| Folder | What is in it |
|---|---|
| `include/aio`, `src` | The core, with no dependencies. Device models, the driver interfaces, the guarded wrappers that hold every safety rule, image fitting, and the Ryujin III protocol and driver |
| `service` | `TrapShackCoolerHub`: runs inside the background service and is the only owner of each cooler. `TrapShackCoolers` (Windows) finds the coolers, serves the app over `\\.\pipe\TrapShackCoolers`, and starts the screen player only when a screen needs it |
| `windows` | The real transports: HID through hidapi, and the screen's WinUSB bulk pipe (adapted from killryujin, MIT) |
| `faces` | Live faces drawn with QPainter, and `TrapShackRGB.exe --screen-player`, the small process that draws faces and plays GIFs |
| `ui` | What the app's Screens page talks to, plus the previews it shows |
| `tests` | Exact-byte tests against fake coolers, run with the address and undefined-behaviour sanitizers (`tests/run_tests.sh`) |

## Safety rules (only in `guarded.cpp` and `policy.cpp`, never in a driver)

- Nothing is written until the cooler reports a firmware its model trusts (`AURJ…` for the Ryujin III). A cooler that stops answering loses that trust until it answers again.
- Experimental devices accept no writes until the user switches on control of that device on the Screens page.
- The pump never goes below its floor (20 %), and the fan in the block never below the speed it reliably spins at (30 %).
- A cooler TrapShack never wrote to is never touched when control ends. One it did drive is handed back to a level set by the liquid temperature: pump 60 % and fan 35 % up to 35 °C, rising to 100 % at 45 °C, and pump 100 % / fan 60 % without a reading. The level follows the liquid while the service runs. When the service stops, it uses the liquid temperature plus 5 °C, and the next start carries on from there if the cooler still runs at that level. With control off, a cooler another program sets is let go of.
- Frames that come faster than a screen takes them are dropped before any work is done on them. A screen is fed its last frame again every 100 ms so the firmware does not fall back to its own clip.
- Flash writes (not used yet) need a fresh confirmation, valid for 30 s and used once. They are never retried, and a failure locks flash until the user unlocks it.

## Devices

| Device | USB id | State |
|---|---|---|
| ASUS ROG Ryujin III White Edition | `0B05:1ADA` | Experimental |
| ASUS ROG Ryujin III Extreme | `0B05:1BCB` | Experimental |
| ASUS ROG Ryujin III 360 | `0B05:1AA2` | Experimental |
| ASUS ROG Ryujin III EVA | `0B05:1ADE` | Experimental |

**Nothing here has run on real hardware yet.** Every test so far uses fake coolers.

What the Ryujin III driver does: reads liquid temperature, pump and fan speed and duty; sets pump and fan duty; shows live frames (pictures, faces, GIFs) on the 320 x 240 screen; and switches back to the built-in display. Storing a GIF in the cooler's own flash is not done. It is the one operation known to wedge the cooler ("flash slot not ready", fixed only by a 30 s power drain), so it waits until the live screen has been checked on real hardware.

Protocol sources: [killryujin](https://github.com/kuroame-dev/killryujin) (MIT) for the screen and the WinUSB pipe, and the status and duty layout documented by [liquidctl](https://github.com/liquidctl/liquidctl) (GPL-3.0, facts only, no code).

## Still to check on real hardware

1. The cooler answers while Armoury Crate is paused, the readings match Armoury Crate's, and Armoury Crate comes back when control is switched off.
2. The pump and the block fan follow Fan Control, and the 20 % and 30 % floors are sensible.
3. A picture stays on the screen. If it flickers back to the ROG clip between frames, the 100 ms keep-alive is too slow.
4. Live faces update every second, and GIFs play smoothly.
5. Switching control off puts the screen back to its own display, and leaves the pump at the hand-back level.
6. Restarting the service brings the chosen picture or face back by itself.

Only after these pass does a model move from Experimental to Verified.

## Adding a device

1. Register its `DeviceModel`: USB id, screen and cooling spec, firmware prefix, HID interface, `Support::Experimental`.
2. Implement the driver interfaces in one file, with its protocol as pure functions covered by exact-byte tests. Use only protocol facts that are written down somewhere; never guess bytes.
3. Ship it as Experimental. Change it to Verified only after a hardware report.

Drivers contain no policy. If a driver needs a rule, the rule belongs in `guarded.cpp`.

## License

GPL-2.0-or-later, like the rest of TrapShack RGB. `windows/WinUsbBulk.cpp` is adapted from killryujin (MIT); its licence is in `windows/LICENSE-killryujin.txt`.
