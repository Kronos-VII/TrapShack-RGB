#!/usr/bin/env python3
"""
Work out which device detectors are for keyboards, mice and the like, so
TrapShack RGB can leave those alone until they are switched on.

    python upstream/find_peripherals.py            # write the list
    python upstream/find_peripherals.py --check    # fail if it is out of date

For every detector registered in Controllers/ it looks at, in this order:
  1. peripheral_overrides.json      decisions made by hand
  2. Razer's device table           the kind next to the USB id
  3. the lighting class it creates  DEVICE_TYPE_KEYBOARD, DEVICE_TYPE_MOUSE ...
  4. its name                       "... Keyboard", "... Mousepad"

When none of them says, the detector counts as a peripheral (so it stays off)
and is listed, for someone to add to peripheral_overrides.json.

sync_upstream.py runs this after bringing in new devices.
"""
import argparse
import glob
import json
import os
import re
import sys

HERE        = os.path.dirname(os.path.abspath(__file__))
ROOT        = os.path.dirname(HERE)
OVERRIDES   = os.path.join(HERE, 'peripheral_overrides.json')
OUTPUT      = os.path.join(ROOT, 'qt', 'TrapShackUI', 'TrapShackPeripheralList.h')

# DEVICE_TYPE_... -> what it is here. Any other type is not a peripheral
KINDS = {
    'KEYBOARD': 'keyboard',
    'KEYPAD':   'keypad',
    'MOUSE':    'mouse',
    'MOUSEMAT': 'mousemat',
    'HEADSET':  'headset',
    'GAMEPAD':  'gamepad',
    'LAPTOP':   'laptop',
}

NOT_A_PERIPHERAL = 'other'

NAME_WORDS = (
    ('mousemat', r'mouse ?(mat|pad)|powerplay|polaris|\bMM\d00'),
    ('keypad',   r'keypad|numpad'),
    ('keyboard', r'keyboard|\bK\d\d\d?\b|strafe'),
    ('mouse',    r'\bmouse\b|\bmice\b|\bM\d\d\b|aerox|rival|dark core|glaive|harpoon|ironclaw|katar|nightsword|sabre|scimitar|slipstream|daedalus'),
    ('headset',  r'headset|razer kraken'),
    ('gamepad',  r'gamepad|joystick|throttle'),
    ('laptop',   r'laptop'),
)


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


def plain(text):
    """Without comments and #defines, names given as a #define spelled out."""
    text    = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    strings = dict(re.findall(r'(?m)^\s*#define\s+(\w+)\s+("[^"\n]*")\s*$', text))
    text    = re.sub(r'(?m)^\s*#define.*(?:\\\n.*)*', '', text)
    text    = re.sub(r'(?m)//.*$', '', text)
    for name, value in strings.items():
        text = re.sub(r'\b%s\b' % name, lambda _: value, text)
    return text


def detectors(text):
    """(name, function, all arguments) of every detector in a source file."""
    for match in re.finditer(r'\b(REGISTER_\w*DETECTOR\w*)\s*\(\s*"([^"]+)"\s*,([^;]*)\)\s*;', text):
        if '_I2C_' not in match.group(1):       # graphics cards, motherboards and memory
            arguments = [a.strip() for a in match.group(3).split(',')]
            yield match.group(2), arguments[0], arguments


def body_of(text, function):
    """The body of a function, or '' when it is not in this file."""
    start = re.search(r'\b%s\s*\([^;{]*\)\s*\{' % re.escape(function), text)
    if not start:
        return ''
    depth, at = 1, start.end()
    while at < len(text) and depth:
        depth += {'{': 1, '}': -1}.get(text[at], 0)
        at    += 1
    return text[start.end():at]


def lighting_types(sources):
    """RGBController class -> the device types its code sets."""
    types = {}
    for text in sources.values():
        found = re.findall(r'\btype\s*=\s*DEVICE_TYPE_(\w+)', text)
        for name in re.findall(r'\b(RGBController_\w+)::\1\s*\(', text):
            types.setdefault(name, set()).update(found)
    return types


def razer_types(sources):
    """RAZER_..._PID -> device type, from Razer's own table."""
    table = {}
    for path, text in sources.items():
        if os.path.basename(path) == 'RazerDevices.cpp':
            table.update(re.findall(r'\b(RAZER_\w+_PID)\s*,\s*DEVICE_TYPE_(\w+)', text))
    return table


def kind_from_types(types):
    """The kind when every type agrees on being (or not being) a peripheral."""
    if not types:
        return None
    kinds = {KINDS.get(t, NOT_A_PERIPHERAL) for t in types}
    if kinds == {NOT_A_PERIPHERAL}:
        return NOT_A_PERIPHERAL
    if NOT_A_PERIPHERAL in kinds:
        return None
    return sorted(kinds)[0] if len(kinds) == 1 else 'keyboard'


def kind_from_name(name):
    for kind, pattern in NAME_WORDS:
        if re.search(pattern, name, re.I):
            return kind
    return None


def classify(sources, overrides):
    """(detector name -> kind, names nothing could be worked out for)"""
    by_class = lighting_types(sources)
    razer    = razer_types(sources)
    kinds    = {}
    unsure   = []

    for path, text in sorted(sources.items()):
        for name, function, arguments in detectors(text):
            body  = body_of(text, function) or text
            types = set(re.findall(r'\bDEVICE_TYPE_(\w+)', body)) - {'UNKNOWN'}
            for cls in re.findall(r'\bRGBController_\w+', body):
                types |= by_class.get(cls, set())

            from_table = [razer[a] for a in arguments if a in razer]
            kind = (overrides.get(name)
                    or (kind_from_types(set(from_table)) if from_table else None)
                    or kind_from_types(types)
                    or kind_from_name(name))

            if kind is None:
                unsure.append(name)
                kind = 'keyboard'

            # One name can have several detectors: any peripheral among them decides
            if kinds.get(name, NOT_A_PERIPHERAL) == NOT_A_PERIPHERAL:
                kinds[name] = kind

    return kinds, sorted(set(unsure))


def header(kinds):
    lines = [
        '/*---------------------------------------------------------*\\',
        '| TrapShackPeripheralList.h                                 |',
        '|                                                           |',
        '|   Every detector for a keyboard, mouse or the like, in    |',
        '|   byte order. Written by upstream/find_peripherals.py:    |',
        '|   change that or peripheral_overrides.json, not this.     |',
        '|                                                           |',
        '|   This file is part of the TrapShack RGB project          |',
        '|   SPDX-License-Identifier: GPL-2.0-or-later               |',
        '\\*---------------------------------------------------------*/',
        '',
        '#pragma once',
        '',
        'namespace TrapShackPeripherals',
        '{',
        '    struct Detector',
        '    {',
        '        const char* name;',
        '        const char* kind;',
        '    };',
        '',
        '    inline constexpr Detector DETECTORS[] =',
        '    {',
    ]
    found = sorted((n, k) for n, k in kinds.items() if k != NOT_A_PERIPHERAL)
    width = max(len(n) for n, _ in found)
    lines += ['        { %s "%s" },' % (('"%s",' % n).ljust(width + 3), k) for n, k in found]
    lines += ['    };', '}', '']
    return '\n'.join(lines)


def load_sources():
    paths = [p for e in ('cpp', 'h') for p in glob.glob(os.path.join(ROOT, 'Controllers', '**', '*.' + e), recursive=True)]
    return {p: plain(read(p)) for p in paths}


def build():
    return classify(load_sources(), json.loads(read(OVERRIDES)))


def refresh():
    """Write the list. Returns the detectors somebody should look at."""
    kinds, unsure = build()
    with open(OUTPUT, 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(header(kinds))
    return unsure


def main():
    parser = argparse.ArgumentParser(description='List the keyboard and mouse detectors.')
    parser.add_argument('--check', action='store_true', help='fail if the list is out of date')
    args = parser.parse_args()

    if args.check:
        if header(build()[0]) != read(OUTPUT).replace('\r\n', '\n'):
            print('%s is out of date: run upstream/find_peripherals.py' % os.path.relpath(OUTPUT, ROOT))
            return 1
        return 0

    for name in refresh():
        print('Not sure about "%s": left off until switched on' % name)
    return 0


if __name__ == '__main__':
    sys.exit(main())
