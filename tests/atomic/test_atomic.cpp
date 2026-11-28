// TrapShack RGB test: crash-safe settings files keep a backup and recover from a damaged file.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include "AtomicFile.h"

static int failures = 0;
static void expect(bool ok, const char* what)
{
    printf("    %s %s\n", ok ? "PASS" : "FAIL", what);
    if(!ok) failures++;
}

int main()
{
    filesystem::path dir = filesystem::temp_directory_path() / "trapshack_atomic_test";
    std::error_code ignore;
    filesystem::remove_all(dir, ignore);
    filesystem::create_directories(dir);

    filesystem::path file = dir / "TrapShackRGB.json";
    nlohmann::json   out;

    expect(!AtomicFile::ReadJson(file, out), "missing file reports nothing to read");

    expect(AtomicFile::WriteJson(file, nlohmann::json{{"version", 1}}), "first save");
    expect(filesystem::exists(file) && !filesystem::exists(AtomicFile::WithSuffix(file, ".tmp")), "no temp file left behind");

    expect(AtomicFile::WriteJson(file, nlohmann::json{{"version", 2}}), "second save");
    expect(AtomicFile::ReadJson(file, out) && out["version"] == 2, "reads the newest save");
    expect(filesystem::exists(AtomicFile::WithSuffix(file, ".bak")), "previous save kept as backup");

    // A crash mid-write in the old code left a truncated file: simulate it
    { std::ofstream damaged(file, std::ios::trunc); damaged << "{ \"version\": 3, \"lig"; }
    out.clear();
    expect(AtomicFile::ReadJson(file, out) && out["version"] == 1, "damaged file falls back to the backup");

    // Main file gone (crash between the two renames)
    filesystem::remove(file);
    out.clear();
    expect(AtomicFile::ReadJson(file, out) && out["version"] == 1, "missing file falls back to the backup");

    filesystem::remove_all(dir, ignore);
    fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1);
}
