# Keeping device support up to date

TrapShack RGB is built on OpenRGB, which adds support for new devices almost every month. This folder brings those updates in automatically, with the TrapShack branding applied, without touching TrapShack's own work.

## Automatic (recommended)

On the 1st of every month, GitHub runs **Sync devices from upstream** (`.github/workflows/upstream-sync.yml`). If upstream added or fixed devices, it opens a pull request called **New device support from upstream**, with a report of what changed, and builds an installer from it. Try that installer, and if it's good, press **Merge**.

You can also start it any time from the **Actions** tab → *Sync devices from upstream* → **Run workflow**.

## By hand

Double-click **5 - Get new device support.bat** in the project folder (needs Git and Python). It shows what would change and asks before applying.

Or from a terminal:

```
python upstream/sync_upstream.py            # preview
python upstream/sync_upstream.py --apply    # apply
python upstream/sync_upstream.py --core     # also merge core engine changes
```

## What it does

- Only device-support folders are synced (Controllers, SMBus, SPD, PCI ids, keyboard layouts, HID/serial/network helpers). The engine, the UI, the service and TrapShack's own controllers are left alone.
- Files TrapShack never changed are replaced with the new upstream version.
- Files TrapShack did change are 3-way merged, so both sets of changes are kept.
- If a merge conflicts, TrapShack's version is kept and the upstream version is saved next to it as `<file>.upstream` for you to look at. Nothing half-merged ends up in the code.
- `upstream/SYNC_REPORT.md` lists everything, including upstream changes outside the synced folders (for example to the build file) that may need a look.
- `upstream/UPSTREAM_COMMIT` records which upstream commit you're synced to.
