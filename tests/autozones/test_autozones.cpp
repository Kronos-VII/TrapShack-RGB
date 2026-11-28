// TrapShack RGB test: empty addressable headers get a working size by themselves, sized ones are left alone.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>
#include <cstdlib>
#include "LogManager.h"
#include "RGBController.h"
#include "TrapShackAutoZones.h"

LogManager* LogManager::instance = nullptr;
LogManager::LogManager() {}
LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager m; return &m; }
void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}

static int failures = 0;
static void expect(bool ok, const char* what)
{
    printf("    %s %s\n", ok ? "PASS" : "FAIL", what);
    if(!ok) failures++;
}

class ZoneController : public RGBController
{
public:
    int configures = 0;

    ZoneController()
    {
        name = "Board"; location = "HID: test";
        mode direct; direct.name = "Direct"; direct.flags = MODE_FLAG_HAS_PER_LED_COLOR; direct.color_mode = MODE_COLORS_PER_LED;
        modes.push_back(direct);

        AddZone("ARGB 1 (empty, big max)", 0, 0, 300, ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE);
        AddZone("ARGB 2 (empty, small max)", 0, 0, 40, ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE);
        AddZone("ARGB 3 (already sized)", 16, 0, 120, ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE | ZONE_FLAG_MANUALLY_CONFIGURED_SIZE);
        AddZone("Logo (fixed)", 1, 1, 1, 0);
        AddZone("Strip (effects-only, min 8)", 0, 8, 60, ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE_EFFECTS_ONLY);
        Rebuild();
    }
    ~ZoneController() { Shutdown(); AccessMutex.unlock(); }

    void AddZone(const char* zn, unsigned count, unsigned mn, unsigned mx, unsigned flags)
    {
        zone z; z.name = zn; z.type = ZONE_TYPE_LINEAR;
        z.leds_count = count; z.leds_min = mn; z.leds_max = mx; z.flags = flags;
        zones.push_back(z);
    }

    void Rebuild()
    {
        leds.clear();
        for(zone& z : zones)
            for(unsigned i = 0; i < z.leds_count; i++) { led l; l.name = z.name; leds.push_back(l); }
        SetupColors();
    }

    void DeviceConfigureZone(int) override { configures++; Rebuild(); }
    void DeviceUpdateLEDs() override {}
    void DeviceUpdateMode() override {}
    void DeviceUpdateZoneLEDs(int) override {}
    void DeviceUpdateSingleLED(int) override {}
};

int main()
{
    ZoneController board;

    bool changed = TrapShackAutoZones::Apply(&board);
    expect(changed, "reports a change so the size is saved");
    expect(board.GetZoneLEDsCount(0) == TrapShackAutoZones::AUTO_SIZE_CAP, "empty header with a big max gets the cap");
    expect(board.GetZoneLEDsCount(1) == 40, "empty header with a small max gets its max");
    expect(board.GetZoneLEDsCount(2) == 16, "already-sized header left alone");
    expect(board.GetZoneLEDsCount(3) == 1, "fixed zone untouched");
    expect(board.GetZoneLEDsCount(4) == 60, "effects-only resizable zone sized too");
    expect(board.GetZoneFlags(0) & ZONE_FLAG_MANUALLY_CONFIGURED_SIZE, "auto size is remembered as configured");
    expect(board.configures == 3, "device told about each resized header once");
    expect(board.GetLEDCount() == 120 + 40 + 16 + 1 + 60, "LED list rebuilt to match");

    int before = board.configures;
    expect(!TrapShackAutoZones::Apply(&board), "second run changes nothing");
    expect(board.configures == before, "no extra device writes on the second run");

    expect(TrapShackAutoZones::ChooseSize(0, 0) == 0, "zero-max zone stays empty");
    expect(TrapShackAutoZones::ChooseSize(150, 300) == 150, "never below the zone minimum");

    fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1);
}
