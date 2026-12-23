#!/usr/bin/env python3
"""
Bring new device support from upstream OpenRGB into TrapShack RGB.

    python upstream/sync_upstream.py            # dry run: show what would change
    python upstream/sync_upstream.py --apply    # apply it

How it works
  1. Fetches upstream OpenRGB (GitHub mirror) into upstream/.cache.
  2. Takes every file that changed upstream since the commit in
     upstream/UPSTREAM_COMMIT, inside the device-support folders
     (Controllers, SMBus, SPD, PCI ids, keyboard layouts ...).
  3. Rebrands the old and the new upstream version exactly the way the
     project was rebranded (rebrand.py), then 3-way merges:
        - file untouched in TrapShack  -> replaced with the new version
        - file changed by TrapShack    -> merged with git merge-file
        - merge conflict               -> TrapShack's file is kept and the
                                          upstream version is saved next to
                                          it as <file>.upstream for review
        - file removed by TrapShack    -> stays removed
  4. Refreshes the list of keyboards and mice (find_peripherals.py), which
     stay off until they are switched on in Devices.
  5. Writes upstream/SYNC_REPORT.md and moves UPSTREAM_COMMIT forward.

Controllers are picked up by the build automatically, so a normal build
after syncing includes the new devices. Changes upstream made to the
build file or the core engine are listed in the report, not applied,
unless you pass --core.

Needs git and Python 3.8+.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE        = os.path.dirname(os.path.abspath(__file__))
ROOT        = os.path.dirname(HERE)
CACHE       = os.path.join(HERE, '.cache', 'openrgb')
UPSTREAM    = 'https://github.com/CalcProgrammer1/OpenRGB.git'
BRANCH      = 'master'

sys.path.insert(0, HERE)
import find_peripherals  # noqa: E402
import rebrand  # noqa: E402

DEVICE_SCOPE = (
    'Controllers/',
    'i2c_smbus/',
    'SPDAccessor/',
    'super_io/',
    'dmiinfo/',
    'pci_ids/',
    'KeyboardLayoutManager/',
    'hidapi_wrapper/',
    'serial_port/',
    'net_port/',
    'scsiapi/',
    'dependencies/hidapi',
    'dependencies/libusb',
    'dependencies/PawnIO/',
)

CORE_SCOPE = (
    'RGBController/',
    'DetectionManager.',
    'ResourceManager.',
    'ProfileManager.',
    'SettingsManager.',
    'NetworkServer.',
    'NetworkClient.',
    'NetworkProtocol.',
)

WATCH = ('OpenRGB.pro', 'dependencies/')


def git(*args, cwd=CACHE, binary=False, check=True):
    result = subprocess.run(['git'] + list(args), cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if check and result.returncode != 0:
        raise RuntimeError('git %s failed: %s' % (' '.join(args), result.stderr.decode(errors='replace')))
    return result.stdout if binary else result.stdout.decode('utf-8', errors='replace')


def fetch():
    if not os.path.isdir(os.path.join(CACHE, '.git')):
        os.makedirs(os.path.dirname(CACHE), exist_ok=True)
        print('Downloading upstream history (first run only)...')
        subprocess.run(['git', 'clone', '--filter=blob:none', '--no-checkout', UPSTREAM, CACHE], check=True)
    else:
        git('fetch', '--quiet', 'origin', BRANCH)
    return git('rev-parse', 'origin/' + BRANCH).strip()


def show(commit, path):
    result = subprocess.run(['git', 'show', '%s:%s' % (commit, path)], cwd=CACHE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return result.stdout if result.returncode == 0 else None


def read(path):
    try:
        with open(path, 'rb') as f:
            return f.read()
    except FileNotFoundError:
        return None


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def merge3(ours, base, theirs):
    """git merge-file on three byte strings. Returns (merged, clean)."""
    with tempfile.TemporaryDirectory() as tmp:
        paths = []
        for name, data in (('ours', ours), ('base', base), ('theirs', theirs)):
            p = os.path.join(tmp, name)
            with open(p, 'wb') as f:
                f.write(data)
            paths.append(p)
        result = subprocess.run(['git', 'merge-file', '-p', '-L', 'TrapShack', '-L', 'previous upstream', '-L', 'new upstream'] + paths,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        return result.stdout, result.returncode == 0


def norm(data):
    """Compare ignoring line endings (the rebrand normalised some files)."""
    return None if data is None else data.replace(b'\r\n', b'\n')


# Trimmed from TrapShack on purpose (other compilers' and 32-bit builds, macOS,
# examples, an unused hidapi copy): never bring them back from upstream
PRUNED = (
    'dependencies/hidapi-win/',
    'dependencies/hidapi-hotplug-win/x86/',
    'dependencies/libusb-1.0.27/MinGW',
    'dependencies/libusb-1.0.27/VS2013/',
    'dependencies/libusb-1.0.27/VS2015/',
    'dependencies/libusb-1.0.27/VS2017/',
    'dependencies/libusb-1.0.27/VS2022/',
    'dependencies/libusb-1.0.27/examples/',
    'dependencies/libusb-1.0.27/VS2019/MS32/',
    'dependencies/libusb-1.0.27/VS2019/MS64/static/',
    'i2c_smbus/MacOS/',
    'scsiapi/scsiapi_macos.c',
    'serial_port/find_usb_serial_port_macos.cpp',
)


def in_scope(path, core):
    if path.startswith(PRUNED):
        return False
    if path.startswith(DEVICE_SCOPE):
        return True
    return core and path.startswith(CORE_SCOPE)


def main():
    parser = argparse.ArgumentParser(description='Sync device support from upstream OpenRGB.')
    parser.add_argument('--apply', action='store_true', help='write the changes (default is a dry run)')
    parser.add_argument('--core', action='store_true', help='also merge core engine files (more likely to need review)')
    parser.add_argument('--to', default=None, help='upstream commit to sync to (default: latest)')
    args = parser.parse_args()

    base = open(os.path.join(HERE, 'UPSTREAM_COMMIT')).read().strip()
    head = fetch()
    if args.to:
        head = git('rev-parse', args.to).strip()

    if head == base:
        print('Already up to date with upstream (%s).' % base[:10])
        return 0

    log = git('log', '--oneline', '--no-merges', '%s..%s' % (base, head))
    changes = git('diff', '--name-status', '--no-renames', base, head).splitlines()

    report = {'updated': [], 'added': [], 'merged': [], 'conflicts': [], 'removed': [], 'kept': [], 'skipped': [], 'watch': []}

    for line in changes:
        status, path = line.split('\t', 1)

        if not in_scope(path, args.core):
            if path.startswith(WATCH) or path in WATCH or path.startswith(CORE_SCOPE):
                report['watch'].append(path)
            continue

        new_rel, _ = rebrand.transform_path(path)
        target     = os.path.join(ROOT, new_rel)

        old_raw = show(base, path) if status != 'A' else None
        new_raw = show(head, path) if status != 'D' else None
        old_t   = rebrand.transform_bytes(path, old_raw) if old_raw is not None else None
        new_t   = rebrand.transform_bytes(path, new_raw) if new_raw is not None else None
        ours    = read(target)

        if new_t is None:
            if ours is not None and norm(ours) == norm(old_t):
                report['removed'].append(new_rel)
                if args.apply:
                    os.remove(target)
            elif ours is not None:
                report['kept'].append(new_rel + '  (removed upstream, but changed in TrapShack)')
            continue

        if ours is None:
            if old_t is None:
                report['added'].append(new_rel)
                if args.apply:
                    write(target, new_t)
            else:
                report['skipped'].append(new_rel + '  (removed in TrapShack)')
            continue

        if norm(ours) == norm(new_t):
            continue

        if old_t is not None and norm(ours) == norm(old_t):
            report['updated'].append(new_rel)
            if args.apply:
                write(target, new_t)
            continue

        merged, clean = merge3(norm(ours), norm(old_t) if old_t is not None else b'', norm(new_t))
        if clean:
            report['merged'].append(new_rel)
            if args.apply:
                write(target, merged)
        else:
            report['conflicts'].append(new_rel)
            if args.apply:
                write(target + '.upstream', new_t)

    lines = ['# Upstream sync report', '',
             'From upstream `%s` to `%s` (%s).' % (base[:10], head[:10], 'applied' if args.apply else 'dry run'), '']
    titles = (('added', 'New files'), ('updated', 'Updated'), ('merged', 'Merged with TrapShack changes'),
              ('conflicts', 'Need a look (kept TrapShack version, upstream saved as .upstream)'),
              ('removed', 'Removed'), ('kept', 'Kept'), ('skipped', 'Skipped'),
              ('watch', 'Changed upstream outside the synced folders (not applied)'))
    for key, title in titles:
        if report[key]:
            lines.append('## %s (%d)' % (title, len(report[key])))
            lines += ['- `%s`' % p for p in report[key]]
            lines.append('')
    if args.apply:
        unsure = find_peripherals.refresh()
        if unsure:
            lines.append('## New devices that may be keyboards or mice (%d)' % len(unsure))
            lines.append('Off until switched on in Devices. Settle it in `upstream/peripheral_overrides.json`.')
            lines += ['- `%s`' % name for name in unsure]
            lines.append('')
    lines += ['## Upstream commits', '', '```', log.strip(), '```', '']
    text = '\n'.join(lines)

    with open(os.path.join(HERE, 'SYNC_REPORT.md'), 'w', encoding='utf-8') as f:
        f.write(text)

    counts = ', '.join('%d %s' % (len(report[k]), k) for k, _ in titles if report[k])
    print('%s: %s' % ('Applied' if args.apply else 'Dry run', counts or 'nothing in scope'))
    print('Details: upstream/SYNC_REPORT.md')

    if args.apply:
        with open(os.path.join(HERE, 'UPSTREAM_COMMIT'), 'w') as f:
            f.write(head + '\n')

    return 1 if report['conflicts'] else 0


if __name__ == '__main__':
    sys.exit(main())
