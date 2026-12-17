# Notice

TrapShack RGB is a modified version of **OpenRGB** (https://gitlab.com/CalcProgrammer1/OpenRGB), copyright Adam Honse and the OpenRGB contributors, released under the GNU General Public License v2 or later. The original author and contributor credits are kept in the header of each source file, and the full licence is in [LICENSE](LICENSE).

## Changes made for TrapShack RGB (27 Nov 2026)

- Renamed the program, files, settings folders, service and installer to TrapShack RGB.
- Replaced the main window with a new interface (`qt/TrapShackUI`): Lighting, Devices, Profiles and Settings pages, accent themes, tray menu and single-instance handling.
- Added a one-click effect engine that maps simple effects onto each device's hardware modes.
- Added automatic saving of the last applied lighting as the startup and resume profile.
- Added background service install / remove / hand-over (`service/`), sleep and resume handling in service mode, below-normal priority and memory trimming once idle.
- Changed the per-device update threads to wait for work instead of polling every millisecond.
- Added Lian Li wireless support (UNI FAN SL / TL / SL-INF / CL Wireless and Strimer Wireless through the TX + RX dongles) in `Controllers/LianLiWirelessController`, including pairing, devices that appear later, and automatic pickup of the dongles.
- Added an optional engine that keeps moving effects in sync across all devices (`qt/TrapShackUI/TrapShackSync.cpp`).
- Added WLED support with automatic network discovery (`Controllers/WLEDController`).
- Added detection safety (crash/freeze guard), late-device retry at startup, and motherboard/RAM lighting health checks.
- Added `upstream/` tooling that merges new device support from upstream OpenRGB, which remains the source of nearly all device drivers in this project.
- Fixed a race where a lighting change made right after a device was detected could be lost.
- Removed the plugin page, SDK client/server tabs, translations and non-Windows packaging files.
- Added a Windows build script, GitHub Actions workflow and Inno Setup installer.
- Added AIO cooler and temperature screen support (`aio/`): pump and fan control through TrapShack Fan Control, live faces, pictures and GIFs on cooler screens, and the Screens page.

## Bundled third-party components

The `dependencies` folder keeps each library's own licence. The installer can also download and run the official PawnIO driver installer (https://pawnio.eu), which is distributed under its own licence.

- **lian-li-linux** (MIT, copyright sgtaziz, https://github.com/sgtaziz/lian-li-linux): the Lian Li wireless dongle protocol, device record layout and RGB upload format were adapted from this project. Licence: `Controllers/LianLiWirelessController/LICENSE-lian-li-linux.txt`.
- **killryujin** (MIT, copyright 2026 killryujin contributors, https://github.com/kuroame-dev/killryujin): the ASUS ROG Ryujin III screen protocol and the WinUSB bulk transfer in `aio/windows/WinUsbBulk.cpp` were adapted from this project, as was the list of Armoury Crate services and programs in `aio/windows/ArmouryPrograms.cpp`. Licence: `aio/windows/LICENSE-killryujin.txt`. The Ryujin III status and duty layout follows the documentation of liquidctl (GPL-3.0); no liquidctl code is used. How its live screen takes frames also follows **cleancode** (MIT, https://github.com/22tw/cleancode) and **ryujin-iii-lcd-linux** (MIT, https://github.com/zaclanzon/ryujin-iii-lcd-linux). What it shows with the PC off is set with the bytes ASUS's own Armoury Crate sends for that; none of its code is used. The Turzx 8.8" screen's commands follow what turing-smart-screen-python (GPL-3.0, https://github.com/mathoudebine/turing-smart-screen-python) documents; none of its code is used.
- **tinyuz** (MIT, copyright housisong, https://github.com/sisong/tinyuz) and the parts of **HDiffPatch** it needs (MIT, https://github.com/sisong/HDiffPatch), in `dependencies/tinyuz`, used to compress animations for Lian Li wireless devices.
