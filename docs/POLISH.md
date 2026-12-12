# Polish checklist

The working list for the "make it feel finished" pass. Each item is ticked
with one line on what changed, or marked **Blocked** with why. Items that can
only be proven on real hardware say so: a fake device passing a test is not
the same as your cooler or fans working.

Legend: `[x]` done · `[ ]` to do · `[~]` partly done · **Blocked** = can't be
finished here, and why.

---

## Part A: what's there today

### A1. Every page, dialog and sheet

The window is one Qt Quick scene (`qt/TrapShackQml/Main.qml`) inside the
classic window (`qt/TrapShackUI/TrapShackWindow.cpp`). The pages talk to C++
through one object, `app` (`TrapShackBridge.cpp`). When the graphics card
can't draw Qt Quick (or "Use the graphics card to draw" is off and Qt Quick
fails), the older Qt Widgets pages in `TrapShackWindow` are shown instead.

| Where | What it does | QML | C++ behind it | Notes |
|---|---|---|---|---|
| Title bar | Logo, page pills, status pill, window buttons | `TitleBar.qml`, `NavPill.qml`, `WindowButton.qml` | `TrapShackWindow` (custom frame, snap) | Pills move sideways when the status pill's text changes width |
| Now Playing dock | Current look, brightness, power, quick colours | `Dock.qml` | `TrapShackLightingPage` | Pages are cut off in a hard line at its top edge |
| Home (Ctrl+1) | 3D PC, Now Playing, fans chart, quick Looks | `HomePage.qml` | Bridge, `TrapShackFansPage` (status) | No cooler/liquid summary yet (D6) |
| Lighting (Ctrl+2) | Colour wheel, recent colours, brightness, speed | `LightingPage.qml`, `ColourPage.qml` | `TrapShackLightingPage` | |
| Effects (Ctrl+3) | Effect cards, sync, fill-in | `EffectsPage.qml`, `EffectCard.qml`, `Orb.qml` | `TrapShackLightingPage`, `TrapShackSync` | |
| Devices (Ctrl+4) | Device tiles, filters, Keyboards & mice | `DevicesPage.qml`, `DeviceTile.qml`, `PeripheralsCard.qml` | `TrapShackDevicesPage` | Lots of empty space at large sizes |
| Device detail | Zones, sizes, rename, colour, Identify | `DevicePage.qml` | `TrapShackDevicesPage` | "Advanced" opens a classic widget panel |
| Fans (Ctrl+5) | Preset, fans list, curve editor | `FansPage.qml`, `FanRow.qml`, `CurveCard.qml` | `TrapShackFansPage` → Fan Control pipe | Subtitle names "NVIDIA" for every PC; no rename/order/hide in the new pages |
| Screens | Coolers and screens: control, picture/GIF/face, Armoury pause | `ScreensPage.qml`, `CoolerCard.qml` | `aio/ui/TrapShackScreens` → `TrapShackCoolers` pipe | |
| Looks | Save, apply, rename, delete Looks | `LooksPage.qml` | `TrapShackWindow` (profiles + `looks/<hex>`) | |
| Settings (Ctrl+7) | Appearance, startup, lighting, updates, other RGB apps, about | `SettingsPage.qml`, `SettingRow.qml` | Bridge `Settings()` / `setSetting()` | Own scroll view, not `ScrollPage`; fixed side margins |
| Welcome | First-run guide (5 steps) | `Welcome.qml` | Bridge | |
| Toasts | Short messages | `Toasts.qml` | Bridge `toast()` | Two toasts in the same millisecond share an id |
| Issue pill + sheet | Other RGB apps that fight over devices | `Sheet.qml` in `Main.qml` | `TrapShackConflicts` | |
| Update window | What's new, install | classic `TrapShackUpdateDialog` | `TrapShackUpdater` | |
| Wireless pairing | Lian Li pairing | classic `TrapShackPairingDialog` | `LianLiWirelessDongle` | |
| Smart lights | Nanoleaf/WLED/etc | classic `TrapShackSmartLightsDialog` | upstream network devices | |
| Advanced (device) | Zone sizes, LED order | classic panel | `TrapShackDevicesPage` | |
| Tray menu | Open, Looks, quit | classic | `TrapShackWindow::UpdateTrayMenu` | |

### A2. Every saved setting

App settings live in `Interface.ini` in the app's settings folder (the
service has its own copy under `service_config` next to the program).

| Setting | Default | Shown in the app? |
|---|---|---|
| `appearance/accent` | crimson `#C8102E`-ish (`TrapShackTheme::DefaultAccent`) | Settings → Appearance |
| `appearance/follow_lighting` | off | Settings → Appearance ("Match the app to my lighting") |
| `ui/software` | off (graphics card draws) | Settings → Appearance |
| `ui/system_titlebar` | off (own title bar) | Settings → Appearance |
| `ui/settings_section` | first section | remembered place, not a choice |
| `ui/peripherals_note_seen` | off | one-time note |
| `behavior/keep_in_tray` | off | Settings → Startup |
| `behavior/lean_v1` | off | one-time memory clean-up marker |
| `updates/auto` | on | Settings → About & updates |
| `updates/last_check` | none | shown as "checked X ago"; cleared each start so the app looks once on opening |
| `updates/skipped` | none | "Skip this version" in the update window |
| `setup/done` | off | Welcome guide |
| `conflicts/ignored` | none | "Ignore" in the issue sheet; un-ignore in Settings → Other RGB apps |
| `health/known_devices`, `health/fans_enabled` | none | memory for the "isn't responding" banner |
| `service/update_asked_for` | none | memory so the service-update question is asked once per build |
| `window/geometry` | centred | remembered window place |
| `lighting/*` (effect, colour, brightness, speed, sync, fill_in, excluded, recent, last_effect) | Static red, full brightness | Lighting/Effects pages |
| `looks/<name in hex>` | none | the Lighting-page state stored with each Look |
| `names/<device>` | none | device rename |
| `TrapShackRGB.json` → `Detectors`, `ProfileManager`, `LianLiWireless`, `TrapShackDevices`, `TrapShackHealth`, `TrapShackPeripherals*` | all detectors on except keyboards & mice | Devices page and Keyboards & mice |
| `fans.json` (Fan Control) | no preset until you pick one | Fans page |
| `coolers/coolers.json` | control off, built-in screen, Armoury pause on | Screens page |

Nothing stored is unused. Two pieces of code were unused (rule 1): the
bridge's `setFanSource` and the Fans page's `sourceOptions`. Removed: the curve
card's own "Follows the CPU / GPU / hotter" picker is the one in use.

### A3. Screen sizes and display scaling

`[x]` The automatic page test now also runs every page, the Fans page scrolled
to the bottom, the Screens page and a device's page at 900x620, 1280x700,
1680x1000, 2560x1440 and 3840x2160, each at 100 %, 150 % and 200 % display
scaling (`TRAPSHACK_SMOKE_SIZES`, "Build TrapShack RGB" workflow). Screenshots
land in `sizes-at-1x`, `sizes-at-15x`, `sizes-at-2x`.

What the current screenshots show (before any polish):

- Pages are cut off in a straight line at the top of the Now Playing dock;
  the last card on long pages is half hidden until you scroll right to the end. (Fixed: B18.)
- The dock and title-bar capsules have dark, square-ish shadow corners.
- Card backgrounds show faint banding in their gradients.
- Small grey text (9–11 px, `#666673`) is hard to read on the dark cards.
- The "all good" status dot uses the accent red, so it reads like a warning.
- The page pills shift left and right when the status pill's text changes.
- Settings and Devices leave a lot of empty space at 1680 px and wider;
  Home's fan chart is large and mostly empty.
- 900x620 works but is tight on Fans and Settings.

### A4. Real bugs and risks, most serious first

**Hardware safety**

1. `[x]` Fan Control: with no temperature reading a fan goes back to its own
   control (BIOS / hub), which is safe. The Fans page already explained a
   missing CPU reading; it now also explains a missing graphics card reading
   for fans set to follow it (B16, 2 new tests).
2. Checked, no change: Fan Control closes its sensor library (`Computer.Close()`)
   only as the program exits, after every fan has been handed back. It runs in
   its own process, so the long-running temperature reads that broke before
   are not affected. Leaving it is also what restores the chip's own fan
   control. Kept on purpose.
3. Checked, no change: pump floors (50 % in Fan Control, 20–30 % on coolers in
   `aio/src/guarded.cpp`), hand-back on exit, Lian Li pump released to full,
   silent-engine hand-back after 10 s.

**Losing your settings**

4. `[x]` Picking a preset borrows every fan; picking Custom again now gives each
   fan its own curve or fixed speed back, also after a restart (2 new Fan
   Control tests).
5. `[x]` Looks can be renamed (B12).

**Crashes and hangs**

6. Checked: the window never waits on the coolers or fan pipes (worker
   threads, 0.5–3 s limits). The update check, diagnostics and service start
   also run off the window's thread.

**Wrong behaviour**

7. `[x]` Old advice to keep Armoury Crate for a Ryujin removed from Settings,
   README, DETAILS and the cooler checklist; they now point to the pause switch.
8. `[x]` The Fans page and curve card no longer say "NVIDIA" on every PC.
9. `[x]` Unused fan-source code removed (see A2).
10. `[x]` Each toast has its own number, so one never closes another; the
    same message twice in a row shows once.

**Cosmetic**: see A3.

---

## Part B: everything works

| # | Item | State |
|---|---|---|
| B1 | Service starts at boot, sleep/resume, user switching, devices dropping out | `[ ]` Needs a real PC: restarts, sleep and a second Windows user can't be done in CI. On your checklist |
| B2 | App finds the service, one-click restart, no stale "not running" | `[~]` Read through: at start the app looks for the background service and uses it when it's there. When it is installed but stopped, Settings says "Startup restore is paused" with a button to turn it back on; an older service gets "Update now"; Fan Control not answering twice shows in the health pill. Not yet covered: the service stopping while the app is already open |
| B3 | 24 h memory/CPU, compact summary log | `[ ]` Needs a day of running on your PC; the logs already stay small (F4) |
| B4 | Clean shutdown/update, nothing left running or locked | `[ ]` Needs installing an update over the top on your PC; the installer already stops the service first (B24) |
| B5 | Pipe limits, timeouts, access rules | `[x]` Proven by `tests/windows/test_pipe.cpp` (runs in every Windows build): a too-long request is refused, a request that blows up still gets an answer, a program that connects and says nothing can't hold up the others or stop the service from closing. Access: the coolers pipe lets signed-in users read and write, the fan bridge is SYSTEM and administrators only |
| B6 | Lean scan, late devices within ~10 s, no duplicates on rescan | `[~]` Proven by `tests/reliability`: a detector that crashes is skipped next time (and "Try again" clears it); devices that show up late are caught by rescans about 20 s and 60 s after start-up, not 10 s; normal rescans never loop. Not yet tested: that a rescan never lists a device twice |
| B7 | Keyboards & mice off = never opened | `[x]` Proven by `tests/detection/test_peripherals.cpp`: a first scan opens only the fan hub; a keyboard switched off is let go of and never opened or written to again (safe-mode scans and the catch-all lighting driver included); switching one on lights only that one |
| B8 | Device page: zones, sizes, rename, colour, Identify saved | `[~]` New checks in the app test: a device's page opens, renaming it sticks (extra spaces trimmed) and an empty name brings its own name back. Zone sizes and colour on real hardware still to check |
| B9 | Motherboard ARGB headers sized; Gigabyte X870E | `[ ]` Needs that board: header sizes can't be guessed (rule 3) |
| B10 | Smooth effects, sensible speed/brightness ends | `[~]` Proven by `tests/sync` and `tests/engine`: keyboards are drawn at about 20 frames a second and RAM at about 10 (what its bus can take), every effect moves, Fire never turns blue or green, brightness and speed reach each device's own range. How the ends of the sliders feel needs your eyes |
| B11 | Rainbow/aurora in step on every device | `[x]` Every drawn effect runs off one clock, so nothing drifts apart. Proven by `tests/sync`: Colour Cycle is the same colour on every device at the same moment and Breathing breathes together. Rainbow, Aurora and the other moving scenes are offset a little per device on purpose, so the colour flows from one device to the next across the PC instead of every device being a copy |
| B12 | Looks: save, load, rename, delete, missing devices | `[~]` Rename added (pencil next to delete; the Look, its lighting settings and "at startup" move to the new name; also in the background service); checked by the app test, with save, apply and delete. Missing devices, read through: a Look loads onto the devices that are there and skips the rest without an error; a cooler that isn't plugged in, or not switched on in TrapShack, keeps its screen as it is. No test unplugs a device yet, so this stays partly done |
| B13 | Match the app to my lighting | `[x]` New checks in the app test: with it on, the colour you pick becomes the app's accent, and a colour too dark to read keeps the last one. Scenes like Rainbow flow through their colours (paused in the background, E6); "Lights off" leaves the accent alone |
| B14 | Power on/off keeps state | `[x]` New check in the app test: the power button turns the lights off, and on again it brings back the same effect, colour and brightness (results in the next CI run) |
| B15 | Presets, curves, fixed, motherboard mode; pump floors | `[x]` Proven by the fan engine tests (54 pass): each preset, your own curve, fixed speed, handing a fan to the motherboard, steady pumps, the 95 °C safety step, graphics card fans staying with the card. Cooler pump/fan floors (20 % / 30 %) proven by the cooler tests |
| B16 | Sensor failure: fans safe and the page says so | `[x]` Missing CPU or graphics card reading: fans go to automatic and the Fans page says which and what to do; a hung sensor driver (30 s) or 3 failed ticks hand every fan back (existing tests) |
| B17 | Match fan speeds, Identify, rename, order, hide fans | `[x]` Rename (pencil by the fan's name; empty = its own name) and Move up/down (kept between runs) added on the Fans page; headers with nothing plugged in were already hidden. Order checked by the app test. Match speeds proven by the fan tests (never speeds a fan up, never to full, pumps never matched); Identify now has a test too (full speed at once, then back to what it was doing) |
| B18 | Nothing hidden under the Now Playing dock on any page | `[x]` Pages run to the window's bottom and fade out behind the dock; every scrolling page (and Home, Settings) ends far enough up that its last card clears the dock; scroll bars stop above it. Checked in the `-fans-bottom` screenshots |
| B19 | Lian Li wireless, Strimers, L-Connect messages, pairing | `[ ]` Needs the Lian Li PC; the pairing window is screenshotted every build |
| B20 | Coolers recover from Armoury Crate, unplugging, sleep, restarts | `[~]` Armoury pause built (`9a6056a`); needs your Ryujin |
| B21 | "8 - Test my cooler.bat" report | `[x]` Looks only: USB IDs, COM ports, Armoury Crate, the service's live cooler answer and its log; saves cooler-test.txt and copies it. Tried on this PC: it found the Ryujin III and the Turzx. |
| B22 | Issue pill: every conflict, Close it / Ignore remembered | `[x]` Every app found is listed; Ignore is saved and "Watch again" undoes it. The screenshot runs used to skip the Ignore setting, so it was never tested: fixed, and the app test now checks both. Cooler alerts now come first in the pill (C4) |
| B23 | Update check every 3 h, popup once, upgrade keeps settings | `[~]` Read through: one small check at start-up then every 3 hours (off in Settings stops it), the "ready" window opens once per version, then it stays in the issue pill. An upgrade installs over the top, so settings and the service's folder stay. Needs one real upgrade to confirm |
| B24 | Installer: shortcuts, clean uninstall, Defender check | `[~]` Read through: Start menu shortcut, optional desktop one; upgrades stop the service and close the app first; uninstall removes the service, the sign-in shortcut and the service folder. The only other app it touches is L-Connect: a choice (ticked to start with) shown only when L-Connect is installed, and put back on uninstall; ASUS services are never touched. "7 - Publish an update.bat" checks Defender doesn't flag the installer. Needs one real install/uninstall to confirm |
| B25 | "6 - Build on this PC.bat" every path | `[x]` Read every step: Visual Studio missing, C++ tools missing, Qt missing (downloads it, and Python first if needed), no internet, compile error, Fan Control failing its self-test, packaging, the optional installer and the zip. Each failure stops with a plain message and opens the log in Notepad; it quotes every path, so a folder with spaces in its name (like yours) is fine |
| B26 | All .bat scripts: plain messages, pause on errors | `[x]` Checked all eight: every error path waits for a key before closing (helpers return to a section that pauses; the build opens its log in Notepad). Nothing needed changing |

## Part C: asked for, not finished

| # | Item | State |
|---|---|---|
| C1 | Fans follow liquid temperature | `[x]` Each fan has "Follows the liquid" once a cooler reports its liquid: the cooler sends it with its pump and fan, the fan engine follows it with its own quiet/balanced/performance curves (about 30 to 42 degrees), and the chart switches to a 20 to 60 degree scale. With no reading it follows the CPU and graphics card and says so. Engine tests (3 new) pass here; service tests run in CI. Needs your Ryujin to confirm real readings |
| C2 | Turzx 8.8" screen | `[ ]` **Plan, waiting for your OK.** The cooler test found it on your PC as USB 1CBE:0088 ("TURZX1.0"), a plain USB device (not a COM port). The only written source is turing-smart-screen-python (GPL-3.0, so facts only, our own code): `library/lcd/lcd_comm_turing_usb.py` lists 0x0088 as 480x1920. Commands are 500-byte packets, DES-encrypted, with PNG or JPEG pictures, a "sync" to start and a brightness command. Plan: a new Experimental screen in the background service, read-only until you switch it on, showing the same faces turned upright, with our own DES code checked against the published test values. Needs your screen to verify. |
| C3 | Screens in Looks | `[x]` Saving a Look also saves what each switched-on cooler screen shows (built-in animation or which live face); loading the Look puts it back. A picture or GIF stays as it is, since the Look would have to carry the file. Checked by the app test |
| C4 | Pump health alerts | `[x]` The cooler service watches every reading: a pump at 0 RPM for 10 s, or liquid at 55 °C or more for 30 s, raises an alert that clears as soon as the reading is healthy. It shows first in the title-bar issue pill with "Open Screens & Coolers". The rule lives in `aio/src/policy.cpp`; 6 new cooler tests pass here |
| C5 | Dim on a schedule / when the PC sleeps or locks | `[ ]` **Plan, waiting for your OK.** Sleep already switches to the "suspend" Look. Dimming needs the background service to scale every device's brightness, including hardware effects, while the app is closed, so it is a bigger change: a "Dim" section in Settings › Lighting (a time window and a level, plus "when the PC locks"), done in the service so it works with the app closed |
| C6 | Faces follow the accent; nicer faces | `[~]` Faces already follow the app's accent (the service is told whenever it changes); nicer faces still to do |
| C7 | Video to GIF trimmer | `[ ]` footprint to be agreed first |
| C8 | Theme packs | `[ ]` A new feature: a plan comes first (your rule for big changes) |
| C9 | Other coolers with screens | `[ ]` Each needs written-down protocol facts and a test on the cooler itself; the Turzx (C2) comes first |
| C10 | GIFs in the Ryujin's own memory | **Blocked**: only after your hardware tests pass (your rule) |

## Part D: organisation and layout

| # | Item | State |
|---|---|---|
| D1 | Same page structure and shared pieces | `[x]` Every page uses the shared title and subtitle, the same scrolling frame, margins (28 px in small windows, 56 px otherwise) and the new 1760 px width limit. Two on purpose: Home is a dashboard with no title, and a device's page has a back button instead. Shared pieces now also include the keyboard ring, the click area and one tooltip style |
| D2 | Settings grouped into eight sections | `[~]` Fans and Coolers & screens sections added (fan control, match speeds, each cooler's Armoury Crate pause, links to the pages), so all eight exist; wording and the fixed side margins still to do |
| D3 | Devices: use the space, health at a glance, grouped | `[~]` Looked at every size: the tiles fill the width (four across at 1680 px, fewer in small windows), with a choice bar to show one kind at a time, and anything stopping lights from working is listed on this page. Not done: a small marker on the tile of the device that has the problem |
| D4 | Fans: preset → fans → curve; pumps grouped | `[x]` The page runs top to bottom: preset and the overall picture, then your pumps and fans, then the chosen fan's curve beside them. Pumps are listed on their own above the fans. In small windows the curve's controls wrap instead of running off the edge |
| D5 | Screens & coolers consistent | `[~]` Each cooler card reads the same way as the rest of the app: readings in the same tiles, "RPM" like everywhere else, its switches named for screen readers, and a warning in the health pill when the pump stops or the liquid runs hot. Still to see on your Ryujin |
| D6 | Home at a glance | `[x]` Home shows, in one screen with no scrolling: what's playing (with colour, brightness and speed), your fans and CPU/GPU temperatures, your devices, effects and quick Looks, and the health pill up top. On big screens it now sits as a centred block (no wider than 1760 px, no taller than 1000 px) instead of stretching |
| D7 | Navigation, Ctrl+1..7, narrow windows | `[x]` Ctrl+1..7 follow the tab order (checked); Ctrl+, opens Settings; every tab shows its name and shortcut on hover, can be reached with Tab and opened with Enter, and is named for screen readers. Narrow windows: tabs switch to icons below 1300 px, checked in the screenshots at every size and scaling (900 px wide at 1x, 1.5x and 2x included): nothing cut off |
| D8 | One voice in the wording | `[~]` Checked the on-screen words: British spelling throughout ("Color Cycle" was the one label left, now "Colour Cycle"; hardware mode names stay as the devices call them), "look" and "Fan Control" used the same way everywhere, and the effect list in DETAILS.md now matches the app (17, Dark Matter was missing). A read of every message for tone still to do |

## Part E: sharp at any size

| # | Item | State |
|---|---|---|
| E1 | Per-monitor DPI, PassThrough rounding | `[x]` Checked against Qt 6.8's own documentation: Qt 6 makes the app "per-monitor aware (V2)" by default and the app ships no manifest that overrides it, so it redraws sharp when moved between screens with different scaling; `startup/startup.cpp` keeps the exact Windows scale (125%, 175%…) instead of rounding it. Screenshots at 1x, 1.5x and 2x come with every Windows build |
| E2 | Vector icons and logo | `[x]` Every icon is drawn from vector paths, so it is sharp at any scaling; the title-bar logo uses the large image and was checked sharp at 1.5x and 2x in the screenshots |
| E3 | One type scale, tabular numbers | `[~]` Every number that changes while you watch (RPM, %, °C, the curve's drag label, the device sliders, the cooler's readings) now uses fixed-width digits, so nothing jiggles as it updates; "rpm" on the cooler card is now "RPM" like everywhere else. A full type-size audit still to do |
| E4 | Crisp 1 px lines | `[x]` Looked at the 1.5x and 2x screenshots: card edges, the fan curve's grid lines and the dock's dividers are clean, with no blurred or doubled lines |
| E5 | Smooth glows, no banding; 3D PC | `[~]` Looked at the screenshots at every size: the background glow, the orbs and the 3D PC are smooth with no visible steps, and the PC stays sharp at 2x. Faint banding in very dark gradients can depend on the monitor, so a look on yours is on the checklist |
| E6 | Shared animation timings, nothing animating when hidden | `[~]` Nothing loops while the app is in the background now: the fan curve's live dot, the device page's pulses and the loading shimmer joined the accent flow, the drifting glow and the title-bar dot in pausing (one shared "in front" switch). Shared timings still to do |
| E7 | Software drawing clean | `[x]` Every screenshot from the Windows build is drawn by Qt's software renderer (no graphics card), at every size and scaling, so each one checked is a check of this mode: glows, cards and the 3D PC all draw cleanly. With "Draw the app with the graphics card" switched off the app also drops the drifting glow, the loading shimmer and the device pulse to save CPU |
| E8 | Previews at real resolution | `[x]` Read through: the cooler-screen preview is drawn at the cooler's own size (its real width and height, round for round screens) by the same code that draws what the cooler gets, then shown at three-quarter size. What you see is what the screen shows |
| E9 | Hover/press/focus states | `[x]` Every shared control (buttons, tabs, switches, round icons, colour dots, effect cards and orbs, device tiles, fan rows, the window buttons, choice bars) lightens on hover and shows the same accent ring when reached with the keyboard, never for the mouse. Buttons and tabs also press in slightly when clicked |
| E10 | Title bar and window edges | `[~]` The Windows build checks the real window on a desktop every time: our own title bar with no white Windows strip above it, and minimise/restore keeps the size. Dragging to the screen edges and the Windows 11 snap menu can't be tested in CI: on your checklist |
| E11 | Before/after screenshots | `[~]` sizes and scaling now captured every build (note: at 2x the test machine's screen is smaller than the biggest windows, so those shots are cut to the screen; the 1x shots cover the big sizes); first look done: fan curve card ran off the right edge at 900 px (fixed: its controls wrap, fan list narrower), pages stretched edge to edge on wide screens (fixed: pages stop at 1760 px and sit in the middle; Home also stops at 1000 px tall and sits in the middle); tooltips were plain white boxes (fixed: a dark rounded hint, used everywhere; a first try that restyled Qt's shared tooltip caused interface warnings in the screenshot run and was replaced); the extra size runs no longer report a false failure about the one-time note |

## Part F: speed, accessibility, diagnostics

| # | Item | State |
|---|---|---|
| F1 | Start-up time | `[~]` The window now times how long it takes to build, writes it to the log ("Window ready in N ms") and the app test fails if it ever passes 5 seconds. First numbers come with the next CI run; nothing sped up yet |
| F2 | No waiting on the window's thread; no work on hidden pages | `[x]` Checked: every call to the service (fans, coolers) and the delayed rescans run on their own threads, never the window's; only the open page is loaded, so a hidden page does no work; endless motion pauses in the background (E6). The one thing left on the window's thread is the quick list of other RGB apps, done once per refresh |
| F3 | Keyboard use and screen-reader names | `[x]` Tab now reaches every shared control: buttons, switches, round icons, the choice pills (arrow keys move between options), fan rows, colour dots, effect cards and orbs, device tiles and the window buttons. Space or Enter presses them, a ring in the accent shows where you are (keyboard only), and each has a name for screen readers (switches take their row's title). The one-off clickable spots (Home's shortcuts and quick looks, the device page's modes, brushes and colours, Settings sections and accents, cooler faces, the dock's power button, the title bar's update and Settings buttons) now work the same way. Left as they are: dragging on the colour wheel and the fan curve, which need a mouse |
| F4 | Logs capped; "Copy diagnostics" | `[x]` "Copy" in Settings → Devices & advanced puts a short report on the clipboard (version, service, fans with readings and notes, coolers with state, firmware, liquid and pump, devices); the Windows user folder is replaced by %USERPROFILE%. Checked by the app test. Logs: only the newest 10 are kept (rotation at each start), and on your PC each is 11 to 19 KB, about one a day, so well under 1 MB in all. No size cap added inside a file: that would mean changing an upstream OpenRGB file for no real gain |

## Part G: tests

| # | Item | State |
|---|---|---|
| G1 | A test for every fix and feature | ongoing |
| G2 | Page test covers every size and scaling | `[x]` see A3 |
| G3 | All checks green, screenshots looked at | ongoing |
