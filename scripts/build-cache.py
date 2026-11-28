#!/usr/bin/env python3
"""Lets the Windows build on GitHub reuse compiled files from the last run.

GitHub checks out every file with a fresh timestamp, so the build tool would
recompile everything. This script decides what really changed by comparing
Git's content hash of each file with the list saved alongside the cache:

  restore  - after the cache is restored: unchanged files get an old timestamp
             (older than the cached object files, so they are skipped), changed
             or new files keep "now" (so they and everything that includes
             them are rebuilt). Files that embed the commit ID or build date
             are always rebuilt.
  save     - before the cache is saved: record every file's content hash.

Content hashes, not commit times, so a stale object can never slip through.
"""
import os
import subprocess
import sys

CACHE_DIR = "_intermediate_release"
MANIFEST  = os.path.join(CACHE_DIR, "source-manifest.txt")
OLD_TIME  = 946684800          # 2000-01-01, older than any cached object

# Objects that embed the commit ID / build date / version: always rebuild
ALWAYS_REBUILD = [
    ".obj/cli.obj",
    ".obj/ResourceManager.obj",
    ".obj/DetectionManager.obj",
    ".obj/LogManager.obj",
    ".obj/TrapShackRGB_resource.res",
]


def tracked_files():
    out = subprocess.run(["git", "ls-files", "-s", "-z"], capture_output=True, check=True).stdout
    files = {}
    for entry in out.split(b"\0"):
        if not entry:
            continue
        meta, path = entry.split(b"\t", 1)
        files[path.decode("utf-8", "surrogateescape")] = meta.split()[1].decode()
    return files


def restore():
    if not os.path.exists(MANIFEST):
        print("No previous build cached - full build.")
        return

    saved = {}
    with open(MANIFEST, encoding="utf-8", errors="surrogateescape") as f:
        for line in f:
            blob, _, path = line.rstrip("\n").partition(" ")
            saved[path] = blob

    unchanged = changed = 0
    for path, blob in tracked_files().items():
        if saved.get(path) == blob and os.path.isfile(path):
            os.utime(path, (OLD_TIME, OLD_TIME))
            unchanged += 1
        else:
            changed += 1

    for obj in ALWAYS_REBUILD:
        try:
            os.remove(os.path.join(CACHE_DIR, obj))
        except FileNotFoundError:
            pass

    print(f"Reusing previous build: {unchanged} files unchanged, {changed} changed or new.")


def save():
    os.makedirs(CACHE_DIR, exist_ok=True)
    with open(MANIFEST, "w", encoding="utf-8", errors="surrogateescape") as f:
        for path, blob in sorted(tracked_files().items()):
            f.write(f"{blob} {path}\n")
    print(f"Saved source list for the next build ({MANIFEST}).")


if __name__ == "__main__":
    {"restore": restore, "save": save}[sys.argv[1]]()
