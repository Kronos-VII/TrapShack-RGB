# TrapShack RGB in detail

Everything TrapShack RGB does, how it stays light, and how to build it. For the quick tour, see the [README](../README.md).

## What you get

- **One-click lighting.** A color wheel and pure LED-true quick colors that apply to every device at once, with a live preview of exactly what you picked.
- **Twenty-six effects.** Fourteen in your color (Static, Breathing, Gradient, Wave, Ripple, Marquee, Meteor, Comet, Pulse, Rain, Visor, Strobe, Starlight and Candle) and twelve scenes with their own colors (Rainbow, Aurora, Color Cycle, Fire, Ocean, Neon, Sunset, Galaxy, Dark Matter, Arctic, Forest and Candy).
- **A second color.** Every moving effect in your color can run between two: "Second Color" on the RGB Lighting page. What would go dark shows the second color instead. The background service draws it on devices whose own effects have just one color. Off until you add one, and kept with your profiles.
- **Favorites first.** The star on an effect moves it to the front of the list.
- **Effects run on the devices themselves.** TrapShack RGB maps each effect onto every device's own hardware modes, so nothing has to keep animating on your CPU. When a device doesn't have an effect built in, the background service draws it for that device so everything matches (Settings → Advanced can turn this off).
- **Remembers your look.** Whatever you apply last is saved and restored at startup and after sleep by a tiny background service.
- **Finds devices on its own.** Coolers, LED controllers, motherboards, RAM and graphics cards are detected automatically, including things you plug in later. Motherboard ARGB headers are sized for you, so you are never asked how many LEDs your fans have.
- **Leaves keyboards and mice alone.** Keyboards, mice, mousepads, headsets, keypads, game controllers and laptop keyboards stay untouched until you switch them on in Devices.
- **Screens you lay out yourself.** Start from a template on the AIO Display or Temperature Display page, or build your own: temperatures, usage, graphs, a clock, text, your logo, and a background, picture or GIF behind it all. Drag things into line, change their order, hide them, undo and redo, and keep the result as a template. The screen itself only changes when you press Apply.
- **GIFs and pictures in three clicks.** Press Add GIF (or drop a file on the cooler), choose only the GIF or your readings on top of it, and press Apply to Cooler. You see it moving before it goes on, and the ones you used stay there for next time.
- **Profiles.** One-click Quick looks (Crimson, Ice, Toxic, Rainbow and more, some of them in two colors, like Fire & Ice), plus your own saved looks like "Gaming" or "Night", from the app or the tray menu, which also has the cooling presets. Change something after applying one and it says so: save the change, or put the profile back. A profile always keeps the lights, and if you like also the screens (what each one shows, a picture or GIF too, with its background and brightness) and the fans (the preset and each fan's own setting). A profile never turns fan control itself on or off.
- **Profiles for games.** Give a profile a game (Windows): it comes on when the game starts, and everything as it was comes back when it closes. TrapShack has to be running, in its window or next to the clock.
- **Try things freely.** Undo on RGB Lighting and Overview goes back one lighting change at a time. The ready-made looks have a tab of their own, and the ones you star come first on Overview. There, a look under the mouse shows on your hardware's pictures, and a cooling preset over your curve, before you pick it.
- **Any color you can see.** Wherever the app asks for a color, the dropper takes it from anything on the screen, with a magnifier and the color's code beside the mouse. Esc or a right click leaves it as it was.
- **Temperatures you read at a glance.** Green is good, amber is warm and red is hot, by the same scale everywhere: the cards, the charts' numbers, the fan page and the cooler and case screens. A processor is warm from 75 °C and hot from 85, a graphics card from 73 and 83, the liquid in a cooler from 40 and 45, and the parts that power the processor (VRM) from 90 and 100. A part of a screen that was given a color of its own keeps it until it is warm.
- **Gaming View.** The controller button at the top puts the app away while you play and leaves a small window with your temperatures, loads, clocks, power and fan speeds, each with the highest it has been. It is drawn without the graphics card, reads every two seconds and only draws what changed. A right click picks which parts it lists, how large it is and how much shines through. It has a smaller size with just the CPU, GPU and liquid, stays over games that run windowed or borderless if you like, and brings the app back on the page you left. Lights, fans and screens carry on as they were. Settings → General can open it by itself when a game that has a profile starts.
- **Little while it is closed.** A page only takes memory for its pictures once you open it. Five minutes after the window is closed to the tray, its pages give their memory back. They are there again when you open it.
- **All Sensors.** On Monitoring: every temperature, load, clock, power and speed the PC reports, by part, with its lowest and highest. That includes a graphics card's hot spot and memory, the motherboard and SSDs. Hard disks aren't asked, so they can sleep, and neither are memory sticks, because their sensors share a line with their lights.
- **A day of readings.** The charts on Overview and Monitoring go back 5 minutes to 24 hours. Drag across a chart to look at that stretch up close. While the app is closed the background service keeps count.
- **The menu by the clock.** The temperatures, the lights on and off, their brightness, your profiles and the cooling presets, without opening the app.
- **Shared screen designs.** Save a template of your own as a `.trapscreen` file and open one from someone else (Custom templates on both display pages).
- **Per-device control when you want it.** Open any device for its own effects, color, brightness, speed and LED counts, and a Paint mode to color single lights by dragging across them. The full engine controls are under "Advanced".
- **Which one is it?** Find It blinks a device's lights for a few seconds, to tell two alike apart. Afterwards they are as they were. Devices that would store every blink in their memory don't have the button.
- **Your colors.** Black and red by default, with ten accent themes or any custom color. "Match the app to my lighting" makes the accent follow your lighting; with a scene like Rainbow it flows slowly through the scene's colors (a lap every 18 seconds, paused while the app is in the background). The logo, window and tray icons follow the accent too.

## Lian Li wireless fans and Strimers

UNI FAN SL Wireless, TL Wireless, SL-INF, SL V4, CL Wireless and Strimer Wireless cables work through Lian Li's two USB dongles (TX and RX).

- **Pairing is built in.** Devices → Add Device → Lian Li Wireless lists every Lian Li wireless device in range. Press Pair and it joins this PC and takes your current lighting. Devices already paired in L-Connect 3 just work. You don't need L-Connect 3 at all.
- **Devices that turn on later show up by themselves**, within about ten seconds, with your current lighting. So do the dongles if you plug them in later.
- **L-Connect 3 must be closed** (tray icon too) because it locks the dongles. The Devices page tells you if it is running, and your devices appear on their own a few seconds after you quit it.

Each effect is rendered once, compressed and uploaded to the devices, which play it on their own. A running effect uses no CPU. The background service checks on the devices every few seconds and re-sends the effect if a device ever drops it, for example after a power cut.

## Sync effects across all devices

Off by default (Sync Mode on the RGB Lighting page). Every brand runs hardware effects on its own clock, so a rainbow on the motherboard, RAM and keyboard drifts apart. With sync on, moving effects are drawn by the background service and streamed to every device that supports direct control. That's 20 frames a second, or 10 for motherboard and RAM lighting, whose bus is slower. Everything moves together, even with the app closed.

- It only writes to the volatile "Direct" mode, never to modes that save to device memory, so it can't wear anything out.
- It uses a little CPU while a moving effect is on, and none at all for static colors, Off, or when sync is off.
- Devices without direct control, and Lian Li wireless devices, keep their hardware effect at the same speed.
- Saved profiles remember whether they were synced.


## Fan Control

TrapShack Fan Control lives on its own page: Quiet, Balanced, Performance and Full speed presets, or your own curve, fixed speed or BIOS control per fan. While you shape a curve, Undo takes back one change at a time and "Back to preset" gives it the preset's shape again; nothing changes until you press Apply. Case fans follow whichever runs hotter, the CPU or the graphics card, each on its own curve. With an AIO's liquid temperature to go by, its fans and the ones on the CPU header follow the liquid, which never jumps the way a CPU does. Graphics cards keep their own fan control (including zero RPM at idle) on every preset, unless you give a graphics card fan its own curve or fixed speed. Fans only slow down once the temperature has really dropped (a couple of degrees of hysteresis), so they never hunt up and down. Every fan is learned as it runs: its real top and bottom speed, and a higher minimum if it ever stalls. "Match fan speeds" steers case fans on different controllers to the same real RPM. It runs in the background service, so your fans keep their settings with the app closed. If the CPU passes 95 °C, the GPU 88 °C or the liquid 50 °C, or a pump stops, everything TrapShack runs goes to full speed. If the service stops or crashes, the fans go back to the BIOS.

### Pumps and VRM fans

A cooler's pump and the small VRM fan in its block have a tab of their own, Cooler, and each its own switch. Both are off until you turn them on, also with fan control on; until then the cooler or the motherboard runs them. A PC where TrapShack already ran them before this version keeps them as they were.

- **What's on each plug.** A motherboard can't tell what is plugged into it, so TrapShack asks: case fans, radiator fans, pump, VRM fan, or a whole cooler on one cable. It can speed one plug up for five seconds so you can hear which it is, and never slows one down to find out. A plug you haven't named stays with the motherboard.
- **How slow a pump may go.** ASUS Ryujin III: 50 %. Arctic Liquid Freezer III: 50 %, from the speeds Arctic publishes. Another cooler whose maker says its pump can be slowed: 60 %. Anything else runs at full speed only. A VRM fan never goes below 30 %. A cooler on one cable runs by its pump's limit.
- **Pump.** One steady speed per preset (50, 60 or 75 %), because changing speed all day is what you hear. It steps up slowly once the liquid passes 40 °C, or the CPU nears its limit.
- **VRM fan.** It follows the VRM temperature where the motherboard reports one, and otherwise the CPU's averaged over most of a minute, so it doesn't rev up and down.
- **Quiet Speed.** Slows the pump or VRM fan from 80 % in small steps, never below its limit, until you say it is quiet enough. It stops by itself when something warms up, when the pump reads 0 RPM, or when you leave.

Only the Ryujin III has been driven on real hardware. Everything on motherboard plugs has been tested in simulation, and is marked Experimental.

### What it drives

It drives motherboard fan headers, graphics card fans, Lian Li wireless fans (every UNI FAN wireless generation including the FLEX range and P28 V2, plus the Lancool 217 and V150 case fans, front and rear) and HydroShift pumps, wired Lian Li UNI HUBs (the first UNI HUB, SL, SL Redragon, AL, SL V2, AL V2, SL-Infinity), the UNI FAN TL hub (every fan on its own), the GALAHAD II Trinity and Vision and HydroShift LCD coolers (fans and pump, with coolant temperature on the LCD models), Corsair Commander Core / Core XT (fans and pump) and Commander Pro, and the USB fan controllers LibreHardwareMonitor supports (NZXT Kraken and Grid, Aqua Computer, Razer PWM hub and more). Devices the lighting side already owns pass speeds on through it, so lighting and fan commands never fight over a device.

It stays light: temperatures are checked every two seconds once things settle (every second while you watch the page or temperatures climb), and it hands its start-up memory back to Windows.

Temperatures and fans are read through [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) (MPL-2.0), using the PawnIO driver. Building it needs the .NET SDK, which `6 - Build on this PC.bat` installs for you.

## Smart lights

**WLED** strips and panels on your network are found automatically. Effects use WLED's own built-in effects, so they run on the light itself and keep going with the PC off. If your router blocks discovery, add a light by its address under Devices → Add Device → WLED Lights. Philips Hue, Nanoleaf, LIFX, Govee, Elgato, Yeelight and E1.31/DDP devices are set up from the same place. What you add or change there is kept when you leave the page.

## Dependable by design

- **Late devices at boot.** The background service remembers which devices you normally have. If some aren't ready when Windows starts (the SMBus driver, USB hubs or the network still waking up), it looks again after about 20 and 60 seconds and lights them up.
- **One bad driver can't take everything down.** If a device's driver crashes twice in a row, or freezes, it is skipped from then on and the Devices page tells you which one, with a Try again button. If one freezes inside the background service, the service restarts itself without it.
- **Motherboard and RAM lighting problems explained.** If the PawnIO driver is missing, the app offers to install it. If another brand's lighting service (ASUS Aura, MSI Center, RGB Fusion, Polychrome, iCUE or SignalRGB) is fighting over hardware you actually have, it says so and can turn it off for you (manual start, put back if you uninstall). Armoury Crate's services are only ever stopped, never set to start by hand, and the AIO Display page can pause Armoury Crate while TrapShack runs a Ryujin cooler. It also warns when HWiNFO can cause flicker.
- **New devices every month.** `upstream/` pulls new device support from upstream and merges it. GitHub does this automatically each month and opens a pull request with a fresh installer to try. See [upstream/README.md](../upstream/README.md).

## Built to stay out of the way

- The background service has no window and runs below normal priority, so games always win.
- Device update threads sleep until there is actually something to send. The old engine woke every device up a thousand times a second just to check; now an idle device costs nothing. In a test with ten idle devices, CPU use went from about 9% of one core to about 0.04%.
- Once the lighting is applied, the service hands its start-up memory back to Windows.
- The app window is only needed to change things. Close it and the lighting stays.

## Install

Run **TrapShack-RGB-Setup.exe**. It installs:

1. TrapShack RGB
2. The PawnIO driver (needed for motherboard and RAM lighting)
3. The background service that restores your lighting

The installer also:

- **Spots other RGB apps that are running** (L-Connect 3, iCUE, SignalRGB, RGB Fusion and others) and offers to close them, so nothing fights over your devices.
- **Can stop L-Connect 3 starting with Windows**, since TrapShack RGB replaces it and it locks the Lian Li wireless receiver. Every change is recorded and put back if you uninstall TrapShack RGB.
- **Upgrades cleanly.** It stops the background service and closes the app first, and keeps your settings and profiles.

Uninstalling removes the service and the sign-in shortcut, and puts L-Connect 3's startup back. It also asks whether to keep your settings and saved profiles. The PawnIO driver stays, because other apps may use it too. You can remove it from Windows Settings if you want.

## Build it yourself

### Easiest: let GitHub build it

Double-click the numbered scripts in the project folder:

| Script | What it does |
|---|---|
| **1 - First time setup.bat** | Run once. Installs Git and the GitHub tool if needed, signs you in through your browser, uploads the project and turns on the monthly device update. |
| **2 - Push my changes.bat** | Sends your changes to GitHub, which builds and tests them. |
| **3 - Check build results.bat** | Shows whether everything passed. Can watch a build live, save the error log of a failed run, and download the app screenshots. |
| **4 - Download latest installer.bat** | Downloads the newest finished installer and offers to install it. |
| **5 - Get new device support.bat** | Optional. GitHub already does this monthly. Pulls new devices from upstream right now. |
| **6 - Build on this PC.bat** | Optional. Gets the newest version from GitHub, then builds everything locally (needs the tools below). Files you changed yourself are kept. |
| **7 - Publish an update.bat** | Sends the build you just made and tried to everyone who has the app. |
| **8 - Test my cooler.bat** | Looks at your cooler and screen and changes nothing. Saves `cooler-test.txt` and copies it, ready to paste into a message. |

The first build takes about 20 to 30 minutes. Every push after that builds a fresh installer.

### On your own PC

You need:

- **Visual Studio 2022** with the "Desktop development with C++" workload
- **Qt 6.8** for **MSVC 2022 64-bit** (from the Qt Online Installer)
- Optional: **Inno Setup 6** to build the installer

Then double-click **6 - Build on this PC.bat**. The finished app ends up in `dist\TrapShack RGB`, and the installer in `dist\TrapShack-RGB-Setup.exe`.

## Automatic testing

Every push and pull request is checked on GitHub before anything ships:

- the whole app is built from scratch
- eight test suites run under memory and thread-race checkers
- the code is scanned for crash and leak bugs (clang-tidy) and for security issues (CodeQL)
- the real app is started headless with six virtual devices and clicked through every screen, effect, profile and dialog, with screenshots saved for you to look at

Results are on the repo's **Actions** tab. See [tests/README.md](../tests/README.md) to run any of it yourself.

## Project layout

| Folder | What's in it |
|---|---|
| `qt/TrapShackQml` | The interface: every page, drawn with Qt Quick |
| `qt/TrapShackUI` | The window, the bridge to the interface, the lighting and sync engine, and the device pages' logic |
| `qt/images`, `qt/TrapShackQml/fonts` | Logo, tray icon and the Outfit and Inter fonts |
| `fans` | TrapShack Fan Control (C#, LibreHardwareMonitor) |
| `service` | Installing, starting and removing the background service |
| `startup` | Program entry, service mode, sleep / resume handling |
| `Controllers` | Support for each device family |
| `installer` | Inno Setup script and installer artwork |
| `scripts` | Packaging script used by the local build and GitHub |

## Command line

| Switch | What it does |
|---|---|
| `--startminimized` | Start hidden in the tray |
| `--service-install` | Install and start the background service (admin) |
| `--service-uninstall` | Stop and remove the background service (admin) |

## License

TrapShack RGB is free software under the GNU General Public License v2 or later. See [LICENSE](../LICENSE) and [NOTICE.md](../NOTICE.md).
