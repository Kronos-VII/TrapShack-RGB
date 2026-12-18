# TrapShack RGB: the instrument redesign

## Intent
TrapShack should look like a precision instrument made by people who know
hardware, not like a generic "gaming RGB" tool. This is the last big restyle;
after it, work goes into features and making each device behave as its maker's
own app does.

## Goals
- Monochrome chrome, colourful content: only the PC preview, effect swatches,
  colours the user picked and hot temperatures carry colour.
- The PC preview is the hero of Home: large, no card, as close to a real
  render as the app can show, lit live in the user's colours.
- Dense, hardware-panel controls (cooling like a mixing console).
- Readouts are data: large, monospaced (Cascadia), left-aligned, no icons.
- A cleaner logo mark, shown once (top of the side menu), and no "TrapShack"
  text printed on the PC picture.

## Non-goals
- No change of toolkit: the app stays Qt/QML (the spec's WinUI notes are
  translated, not followed).
- No feature removed: Screens and Devices stay.

## Anti-goals
- Glow, neon or gradients on chrome. Animated page transitions. Anything that
  makes it look like a template.

## Decisions (agreed 2026-12-17)
- Accent: the existing crimson, used only for the selected page, the primary
  button, focus, and a hot temperature.
- Left side menu (200 px, 52 px collapsed): Home, Lighting, Cooling, Screens,
  Devices, Temps; Settings at the bottom. Logo at the top, centred.
- Home: PC render, one row of numbers (CPU, GPU, fans, pump), two small panels
  (active effect, devices). Read-only.
- Cooling: every fan visible as a compact panel with speed, Auto/Manual and its
  curve; the pump first.
- Lighting: live preview strip, effect thumbnails, speed / direction / colours /
  zones; changes apply at once.
- Temps: four large readings, a 30-minute graph, every sensor with its maximum.
- Tokens from the brief: backgrounds #0A0A0C / #111114 / #1A1A1F, text
  #E8E8EC / #8A8A94 / #4A4A54, radii 8 / 4 / 12, 8 px grid, Segoe UI Variable
  and Cascadia Code, no shadows. Motion: 100 ms, nothing else animates.
- Mockups of each page are shown before anything is merged.

## Approaches considered
1. Rewrite in WinUI 3, as the brief's notes say: loses every feature and the
   service integration. Rejected.
2. Restyle the Qt app in place (chosen): same features, new look.
For the PC picture:
1. Keep drawing it with shapes: cannot look rendered. Rejected.
2. Render it once, offline, as a light-off picture plus one light picture per
   zone (front fans, top fans, side fans, GPU, RAM, pump), and add them up
   live in a shader, each zone in its current colour (chosen). Light adds up,
   so this is how the real scene would look in any colours, at no cost at run
   time.

## Left to the builder
How the renderer is written, the exact zone split, sizes of the side menu
icons, how each page reflows in small windows.
