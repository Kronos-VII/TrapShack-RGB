<div align="center">

<img src="qt/images/logo.png" width="104" alt="TrapShack RGB logo">

# TrapShack RGB

**One app for all your RGB and fans.**<br>
Pick a color, pick an effect, done. Every brand, one place, and it stays that way after every restart.

[![Download](https://img.shields.io/github/v/release/Kronos-VII/TrapShack-RGB?label=download&style=for-the-badge&color=e3171e)](https://github.com/Kronos-VII/TrapShack-RGB/releases/latest)
&nbsp;
[![Build](https://img.shields.io/github/actions/workflow/status/Kronos-VII/TrapShack-RGB/build-windows.yml?branch=main&label=build&style=for-the-badge)](https://github.com/Kronos-VII/TrapShack-RGB/actions/workflows/build-windows.yml)
&nbsp;
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-1f1f26?style=for-the-badge&logo=windows11&logoColor=white)
&nbsp;
[![License](https://img.shields.io/badge/license-GPL--2.0--or--later-1f1f26?style=for-the-badge)](LICENSE)

<br>

<img src="docs/screenshots/home.png" width="900" alt="The Overview page: temperatures, connected hardware, the cooling curve and the temperature history">

</div>

<br>

## Why TrapShack RGB

- **One click, every device.** A color or an effect goes to your motherboard, RAM, graphics card, fans, strips and coolers at once, whatever the brand. Keyboards and mice join in when you switch them on.
- **Remembers your look.** A tiny background service puts your lighting back at startup and after sleep, without the app open.
- **Fan control built in.** Quiet, Balanced, Performance or your own curves. Fans follow your CPU and graphics card smoothly and never hunt up and down.
- **Light on your PC.** Effects run on the devices themselves where they can. An idle PC costs next to nothing, and games always come first.
- **The app matches your lights.** Pick any accent color, or let the app follow your lighting. With Rainbow or Aurora playing, the whole app slowly flows through the same colors.
- **Finds everything on its own,** including devices you plug in later, Lian Li wireless fans and WLED lights on your network.

## A look around

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/lighting.png" alt="RGB Lighting"><br><b>RGB Lighting.</b> Twenty-six effects and scenes, each with its own moving preview. Pick a color, a speed and a direction, for every device or just one.</td>
    <td width="50%"><img src="docs/screenshots/fans.png" alt="Fan & Pump"><br><b>Fan & Pump.</b> Presets, live temperatures and a curve you can drag for every fan. A pump and VRM fan each have their own switch and safe limits, both off until you turn them on.</td>
  </tr>
  <tr>
    <td><img src="docs/screenshots/aio.png" alt="AIO Display"><br><b>AIO Display.</b> Your cooler's screen: ready layouts, your own pictures and GIFs, or a layout you build yourself.</td>
    <td><img src="docs/screenshots/screens.png" alt="Temperature Display"><br><b>Temperature Display.</b> Lay out a screen inside your case: drag temperatures, a clock, text and your logo into place.</td>
  </tr>
  <tr>
    <td><img src="docs/screenshots/temps.png" alt="Monitoring"><br><b>Monitoring.</b> Temperatures, load, fan and pump speeds over time, and every sensor in your PC with its lowest and highest.</td>
    <td><img src="docs/screenshots/devices.png" alt="Devices"><br><b>Devices.</b> Everything that was found. Open one for its own effect, color and Paint mode for single LEDs.</td>
  </tr>
  <tr>
    <td><img src="docs/screenshots/profiles.png" alt="Profiles"><br><b>Profiles.</b> Lights, screens and cooling under one name, shown the way they light your PC. One can come on with a game.</td>
    <td align="center"><img src="docs/screenshots/gaming-view.png" height="330" alt="Gaming View"><br><b>Gaming View.</b> The app steps aside while you play and leaves your temperatures in a small, light window.</td>
  </tr>
  <tr>
    <td><img src="docs/screenshots/device.png" alt="One device"><br><b>One device.</b> A live view of every light, with its own color, brightness and speed.</td>
    <td><img src="docs/screenshots/settings.png" alt="Settings"><br><b>Settings.</b> Accent color, startup, the background service and updates. Everything saves straight away.</td>
  </tr>
</table>

## What it works with

| | |
|---|---|
| **Motherboards** | ASUS, MSI, Gigabyte, ASRock and more, including the ARGB headers (sized for you) |
| **RAM** | Most RGB memory: G.Skill, Corsair, Kingston FURY, TeamGroup, ADATA XPG and more |
| **Graphics cards** | NVIDIA and AMD cards from the major brands |
| **Fans and coolers** | Lian Li UNI FAN wired hubs, the TL hub and every wireless generation, GALAHAD II and HydroShift coolers, Strimers and Lancool case fans; Corsair Commander; NZXT Kraken and Grid; ASUS ROG Ryujin III pump, fan and screen, and the Turzx 8.8" screen (both experimental); any ARGB fans on your motherboard's headers |
| **Peripherals** | Keyboards, mice, headsets and mousepads from Razer, Logitech, Corsair, SteelSeries, HyperX and many more |
| **Smart lights** | WLED (found on its own), Philips Hue, Nanoleaf, LIFX, Govee, Elgato, Yeelight, E1.31 and DDP |

Support for new devices arrives every month.

## Install

1. Download **TrapShack-RGB-Setup.exe** from the [latest release](https://github.com/Kronos-VII/TrapShack-RGB/releases/latest).
2. Run it. It installs the app, the PawnIO driver (for motherboard and RAM lighting) and the background service.
3. Open TrapShack RGB. A short welcome walks you through your devices, a look, your fans and startup.

The installer spots other RGB apps that are running (L-Connect 3, iCUE, SignalRGB, RGB Fusion and others) and offers to close them so nothing fights over your devices. Upgrades keep your settings. Uninstalling puts everything back.

## Good to know

<details>
<summary><b>Can I keep Armoury Crate, iCUE or L-Connect?</b></summary>
<br>
Two apps driving the same lights will fight. TrapShack RGB tells you when one is running and which of your devices it affects. If you want to keep one, choose Ignore in Settings → Other Apps and it won't be flagged again. For an ASUS Ryujin cooler you don't need Armoury Crate: TrapShack runs its pump, fans and screen, and pauses Armoury Crate only while it does (AIO Display page).
</details>

<details>
<summary><b>Will it slow down my games?</b></summary>
<br>
No. Effects run on the devices' own hardware wherever possible, the background service runs below normal priority, and an idle device costs nothing. Closing the app keeps your lighting and fans running.
</details>

<details>
<summary><b>What happens to my fans if something goes wrong?</b></summary>
<br>
If the CPU passes 95 °C or the graphics card 88 °C, every fan goes to full speed straight away. If the fan service ever stops, your fans go back to your motherboard's own BIOS curve.
</details>

<details>
<summary><b>Some of my lights don't change</b></summary>
<br>
Turn off Windows Dynamic Lighting (Windows Settings → Personalization → Dynamic Lighting → "Use Dynamic Lighting on my devices"), close other RGB apps, then press Refresh on the Devices page. Settings → Advanced → Collect diagnostics puts everything needed for a bug report in one folder.
</details>

## More

- [Everything in detail](docs/DETAILS.md): Lian Li wireless pairing, effect sync, fan control internals, smart lights, reliability, and how it stays light
- [Build it yourself](docs/DETAILS.md#build-it-yourself) with the numbered scripts in the project folder
- [Automatic testing](docs/DETAILS.md#automatic-testing): every change is built and clicked through on Windows and Linux

## Credits and license

The open source work TrapShack RGB is built on, and everyone behind it, is credited in [NOTICE.md](NOTICE.md). Temperatures and fans are read with [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) through the [PawnIO](https://pawnio.eu/) driver. Fonts: [Outfit](https://fonts.google.com/specimen/Outfit) and [Inter](https://rsms.me/inter/) (SIL Open Font License).

Free software under the GNU General Public License v2 or later. See [LICENSE](LICENSE).
