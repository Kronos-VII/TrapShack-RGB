# Instrument Redesign Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Restyle TrapShack's QML app as a quiet, monochrome instrument with a rendered, live-lit PC as the hero.

**Architecture:** Same Qt/QML app and bridge (`app`, `screens`). New tokens in `Main.qml`'s `theme`, a left side menu replacing the tab capsule, and reworked pages. The PC is rendered once offline by a small C++ path tracer into a light-off image plus one light image per zone; a C++ `PcRender` item adds them up live in the zones' colours.

**Tech Stack:** Qt 6.8.3 QML/Quick, C++17 (MSVC), qmake. No new libraries, no shaders (Qt Shader Tools is not installed).

**Spec:** `docs/superpowers/specs/2026-12-17-instrument-redesign-design.md`

## Global Constraints
- Colours: bg #0A0A0C / surface #111114 / elevated #1A1A1F; text #E8E8EC / #8A8A94 / #4A4A54; accent = the user's crimson (`app.accent`), only on the selected page, primary button, focus, hot temperature.
- Radii 8 (panels, inputs), 4 (small), 12 (PC preview). Spacing multiples of 8. No shadows, no glow on chrome.
- Fonts: Segoe UI Variable (bundled `SegUIVar.ttf` if present, else system) for text, Cascadia Code for every number.
- Motion: 100 ms ease-out on the side menu only; no page transitions.
- No feature removed; all existing bridge calls keep working; Welcome flow keeps working.
- No warnings in the build; viewer runs without new QML errors.
- The logo appears once (side menu top, 36 px); no "TrapShack" text on the PC picture.

## Review Focus
1. Small windows (1000 x 760, display scaling 150 %): side menu collapses to 52 px icons; pages scroll, nothing overlaps.
2. No fan readings / no service: every number shows "--", panels stay laid out, no NaN.
3. Effects with many colours (Rainbow, Wave): the PC zones show distinct colours and animate at 30 fps without the app using noticeably more CPU (composition only when colours change).
4. A user accent that is not red (Settings accent picker): chrome stays grey, only the four accent places change.
5. Window dragging and the window buttons still work with the new top strip (the `setTitleBar` hit-test rectangles).

---

### Task 1: Tokens, fonts and the side menu
**Files:** Modify `qt/TrapShackQml/Main.qml`, `TitleBar.qml`, `LogoMark.qml`, `qml.qrc`; Create `qt/TrapShackQml/SideMenu.qml`; replace `qt/images/logo*.{svg,png}`.
**Produces:** `theme.bg0/bg1/bg2`, `theme.text/text2/text3`, `theme.mono` (font family), `theme.r/rSmall/rHero` (8/4/12); `SideMenu { expanded: bool }`; `root.go(page)` unchanged; page "temps" added.
- [ ] Theme tokens and `theme.mono`; remove gradients/glows from shared parts (Card, Btn, NavPill, Chip, Segmented, Toggle, Dock).
- [ ] SideMenu: logo 36 px centred, Home, Lighting, Cooling (page "fans"), Screens (only when `screens.any`), Devices, Temps; Settings in the footer; active = bg2 + 2 px accent bar; collapses below 1120 px wide.
- [ ] TitleBar becomes a thin drag strip with status pill and window buttons; `report()` still sends their rectangles.
- [ ] New logo mark (SVG, single colour + accent detail), exported to the existing PNG names.
- [ ] Build; viewer shots `home.png`, `devices.png` at 1680 x 1000 and 1000 x 760; commit.

### Task 2: The rendered PC
**Files:** Create `tools/pcrender/pcrender.cpp` (+ `build.cmd`), `qt/TrapShackUI/PcRender.{h,cpp}`, `qt/images/pc/{base,front,top,bottom,gpu,ram,pump}.png`; Modify `TrapShackRGB.pro`, the QML registration in `TrapShackBridge.cpp`, `qml.qrc`.
**Produces:** QML type `PcRender { zones: [color x6] ; lit: bool }`.
- [ ] Offline renderer: Monte-Carlo path tracer of the same case (glass side and front, 9 fans with blades and rings, GPU with shroud, 2 RAM sticks, AIO pump with screen, radiator, cables, motherboard), camera at the current 3/4 view, 1400 x 1050, one pass with all lights off (soft studio light) and one pass per zone with only that zone's emitters white. Linear float, written as 8-bit PNG with sRGB encoding.
- [ ] Pure function `Compose(base, layers, colours) -> QImage` in `PcRender.cpp`: linear add, clamp. Test in `tests/engine/test_pc_compose.cpp`: black colours give the base exactly; one white zone gives base + layer; two zones add; values clamp at 255.
- [ ] `PcRender` QQuickPaintedItem recomposes only when a colour changes; Home's zone colours come from the current effect frame (same source the old drawing used).
- [ ] Viewer shot; commit.

### Task 3: Home
**Files:** Modify `HomePage.qml`.
- [ ] PC render as the hero (no card), one row of numbers (CPU, GPU, fans rpm, pump %) in `theme.mono` 28 px with 11 px labels, two panels below (active effect with "Change" link to Lighting; devices count and state). Looks row removed from Home (they stay on Lighting).
- [ ] Viewer shots at both sizes; commit.

### Task 4: Cooling
**Files:** Modify `FansPage.qml`, `FanRow.qml`, `CurveCard.qml`, `CoolerCard.qml` (pump/fan part only).
- [ ] Pump panel first when a cooler is controlled, then each fan: name, rpm (mono 28), Auto/Manual segmented, its curve (flat, faint grid), min/max line. All fans visible.
- [ ] Shots; commit.

### Task 5: Lighting
**Files:** Modify `LightingPage.qml`, `EffectPicker.qml`, `EffectCard.qml`, `SavedLooks.qml`.
- [ ] Preview strip (the PC render, cropped wide, 160 px), effect thumbnails 48 px (accent 2 px border on the active one), customise panel: speed slider with mono value, direction, colour swatches 48 x 24, zones segmented; looks below.
- [ ] Shots; commit.

### Task 6: Temps
**Files:** Create `qt/TrapShackQml/TempsPage.qml`; Modify `TrapShackBridge.{h,cpp}` only if a 30-minute history is not already kept in QML (`root.tempHistory` exists).
- [ ] Four large readings (CPU, GPU, liquid, CPU load or a second sensor the bridge has), line graph of CPU over 30 min, sensor list with maximum since start; a hot value turns accent.
- [ ] Shots; commit.

### Task 7: Screens, Devices, Settings, Welcome in the new style
- [ ] Apply tokens and flat panels; no layout changes beyond that. Shots; commit.

### Task 8: Check and hand over
- [ ] Full build without warnings; aio tests; viewer at both sizes; `tests/run_tests.sh` parts that run on Windows.
- [ ] Show the user the screenshots; push and open a PR only after their yes.
