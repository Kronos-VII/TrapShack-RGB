#!/usr/bin/env python3
"""
The TrapShack RGB rebrand, as reusable functions.

Exactly the transformation that turned the upstream OpenRGB tree into
TrapShack RGB, so upstream updates can be rebranded the same way:
  * code identifiers:  OpenRGB -> TrapShackRGB, OPENRGB -> TRAPSHACKRGB, openrgb -> trapshackrgb
  * prose (strings/comments): standalone "OpenRGB" -> "TrapShack RGB"
  * URLs are kept; upstream wiki/issue links in comments become a plain note
  * all-caps OPENRGB inside string literals is kept (fixed-size file magics)
  * comment boxes are re-aligned after names change length
"""
import os
import re

SKIP_DIRS = {'.gitlab', 'debian', 'fedora', 'flatpak', 'Documentation', '.vscode', '.github'}
SKIP_REL  = {'qt/i18n', }
SKIP_FILES = {'.gitlab-ci.yml', 'README.md', 'CONTRIBUTING.md'}
KEEP_SCRIPTS = {'git-get-branch.ps1', 'git-get-branch.sh'}

C_EXT = {'.c', '.cpp', '.h', '.hpp', '.mm', '.cc'}
TEXT_EXT = {'.pro', '.qrc', '.ui', '.in', '.desktop', '.xml', '.conf', '.service', '.ps1', '.sh',
            '.bat', '.txt', '.json', '.yml', '.yaml', '.plist', '.rc', '.editorconfig', '.gitignore', '.lua'}

ID = r'[A-Za-z0-9_]'

def rename_name(name):
    name = name.replace('org.openrgb.OpenRGB', 'TrapShackRGB')
    name = name.replace('OpenRGB', 'TrapShackRGB').replace('openrgb', 'trapshackrgb').replace('OPENRGB', 'TRAPSHACKRGB')
    return name

def code_rule(s):
    s = s.replace('OpenRGB', 'TrapShackRGB')
    s = s.replace('OPENRGB', 'TRAPSHACKRGB')
    s = s.replace('openrgb', 'trapshackrgb')
    return s

URL_RE = re.compile(r'https?://[^\s"\'<>)]+')

def prose_rule(s, in_string):
    # protect URLs
    parts = []
    last = 0
    for m in URL_RE.finditer(s):
        parts.append(('t', s[last:m.start()]))
        parts.append(('u', m.group(0)))
        last = m.end()
    parts.append(('t', s[last:]))
    out = []
    for kind, txt in parts:
        if kind == 'u':
            out.append(txt)
            continue
        def repl(m):
            start, end = m.start(), m.end()
            before = txt[start-1] if start > 0 else ''
            after  = txt[end] if end < len(txt) else ''
            joined = (before and re.match(ID, before)) or (after and (re.match(ID, after) or after == '.' and end+1 < len(txt) and txt[end+1].isalpha()))
            return 'TrapShackRGB' if joined else 'TrapShack RGB'
        txt = re.sub(r'OpenRGB', repl, txt)
        txt = txt.replace('org.openrgb.TrapShackRGB', 'TrapShackRGB')
        txt = txt.replace('openrgb', 'trapshackrgb')
        if not in_string:
            txt = txt.replace('OPENRGB', 'TRAPSHACKRGB')
        out.append(txt)
    return ''.join(out)

def transform_c(text):
    out = []
    i, n = 0, len(text)
    code_start = 0
    def flush_code(upto):
        out.append(code_rule(text[code_start:upto]))
    while i < n:
        c = text[i]
        if c == '/' and i+1 < n and text[i+1] == '/':
            flush_code(i)
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(prose_rule(text[i:j], False))
            i = j; code_start = i; continue
        if c == '/' and i+1 < n and text[i+1] == '*':
            flush_code(i)
            j = text.find('*/', i+2)
            j = n if j < 0 else j+2
            out.append(prose_rule(text[i:j], False))
            i = j; code_start = i; continue
        if c == '"':
            flush_code(i)
            j = i+1
            while j < n and text[j] != '"':
                if text[j] == '\\': j += 2
                elif text[j] == '\n': break
                else: j += 1
            j = min(j+1, n)
            out.append(prose_rule(text[i:j], True))
            i = j; code_start = i; continue
        if c == "'":
            # char literal; skip digit separators like 1'000 (rare)
            j = i+1
            while j < n and text[j] != "'":
                if text[j] == '\\': j += 2
                elif text[j] == '\n': break
                else: j += 1
            i = min(j+1, n)
            continue
        i += 1
    flush_code(n)
    return ''.join(out)

STRING_TAG = re.compile(r'(<string[^>]*>)(.*?)(</string>)', re.S)
def transform_ui(text):
    pieces = []
    last = 0
    for m in STRING_TAG.finditer(text):
        pieces.append(code_rule(text[last:m.start()]))
        pieces.append(m.group(1) + prose_rule(m.group(2), True) + m.group(3))
        last = m.end()
    pieces.append(code_rule(text[last:]))
    return ''.join(pieces)




UPSTREAM_URL_RE = re.compile(r'https?://(?:gitlab\.com/CalcProgrammer1/OpenRGB|openrgb\.org|gitlab\.com/OpenRGBDevelopers)[^\s"\'<>)]*')


def transform_path(path):
    """Upstream relative path (forward slashes) -> (TrapShack path, is_dependency)."""
    parts = path.split('/')
    is_dep = parts[0] == 'dependencies'
    if is_dep:
        return path, True
    return '/'.join(rename_name(p) for p in parts), False


BOX_LINE = re.compile(r'^(\s*\|.*?)( +)\|(\s*)$')


def fix_boxes(original, text):
    """Keep '|' comment box edges where they were on lines the rebrand
    made longer or shorter (line count never changes)."""
    old_lines = original.split('\n')
    new_lines = text.split('\n')
    if len(old_lines) != len(new_lines):
        return text
    for i, (old, new) in enumerate(zip(old_lines, new_lines)):
        if old == new:
            continue
        mo = BOX_LINE.match(old)
        mn = BOX_LINE.match(new)
        if not mo or not mn:
            continue
        delta = len(new) - len(old)
        spaces = len(mn.group(2))
        target = spaces - delta
        if target < 1:
            target = 1
        new_lines[i] = mn.group(1) + ' ' * target + '|' + mn.group(3)
    return '\n'.join(new_lines)


def strip_upstream_urls(text):
    return UPSTREAM_URL_RE.sub('upstream project documentation', text)


def transform_text(path, text):
    name = path.split('/')[-1]
    ext = os.path.splitext(name)[1].lower()
    if ext in C_EXT:
        new = transform_c(text)
        new = fix_boxes(text, new)
    elif ext == '.ui':
        new = transform_ui(text)
    elif ext in TEXT_EXT or name in ('.editorconfig', '.gitignore'):
        new = code_rule(text)
    else:
        return text
    new = new.replace('org.trapshackrgb.TrapShackRGB', 'TrapShackRGB')
    return new


def transform_bytes(path, data):
    """Rebrand one upstream file's bytes."""
    if data is None:
        return None
    rel, is_dep = transform_path(path)
    name = path.split('/')[-1]
    ext = os.path.splitext(name)[1].lower()
    if is_dep or name == 'LICENSE':
        return data
    if ext not in C_EXT and ext not in TEXT_EXT and name not in ('.editorconfig', '.gitignore'):
        return data
    try:
        text, enc = data.decode('utf-8'), 'utf-8'
    except UnicodeDecodeError:
        text, enc = data.decode('latin-1'), 'latin-1'
    return transform_text(path, text).encode(enc)
