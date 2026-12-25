// TrapShack RGB test: Lighting engine: effect-to-mode mapping, brightness/speed, live vs final apply, and the device-thread wake-up (incl. the startup race fix).
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
// Host-side test harness for the TrapShack lighting engine and the
// event-driven device thread. Not part of the app.
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <chrono>
#include <thread>
#include <atomic>
#include "LogManager.h"
#include "RGBController.h"
#include "TrapShackLighting.h"

LogManager* LogManager::instance = nullptr;
LogManager::LogManager() {}
LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager m; return &m; }
void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}

class TestController : public RGBController
{
public:
    std::atomic<int> mode_writes{0}, led_writes{0};
    TestController(std::vector<std::pair<std::string,unsigned>> mode_list)
    {
        name = "Test"; location = "I2C: 0x40";
        for(auto& m : mode_list)
        {
            mode md; md.name = m.first; md.flags = m.second;
            md.speed_min = 0; md.speed_max = 4; md.speed = 2;
            md.brightness_min = 0; md.brightness_max = 255; md.brightness = 255;
            md.colors_min = 1; md.colors_max = 2;
            if(md.flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR) { md.colors.resize(1); md.color_mode = MODE_COLORS_MODE_SPECIFIC; }
            else if(md.flags & MODE_FLAG_HAS_PER_LED_COLOR) md.color_mode = MODE_COLORS_PER_LED;
            else md.color_mode = MODE_COLORS_NONE;
            modes.push_back(md);
        }
        zone z; z.name = "Z"; z.type = ZONE_TYPE_LINEAR; z.leds_min = z.leds_max = z.leds_count = 4;
        zones.push_back(z);
        for(int i=0;i<4;i++){ led l; l.name = "L"+std::to_string(i); leds.push_back(l);} 
        SetupColors();
    }
    ~TestController() { Shutdown(); AccessMutex.unlock(); }
    void DeviceUpdateLEDs() override { led_writes++; }
    void DeviceUpdateMode() override { mode_writes++; }
    void DeviceUpdateZoneLEDs(int) override {}
    void DeviceUpdateSingleLED(int) override {}
};

static void wait_ms(int ms){ std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int main()
{
    const unsigned PL = MODE_FLAG_HAS_PER_LED_COLOR, MS = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR,
                   SP = MODE_FLAG_HAS_SPEED, BR = MODE_FLAG_HAS_BRIGHTNESS, RND = MODE_FLAG_HAS_RANDOM_COLOR,
                   AS = MODE_FLAG_AUTOMATIC_SAVE;

    // Device A: typical motherboard
    TestController a({{"Direct",PL},{"Off",0},{"Static",MS|BR},{"Breathing",MS|SP|BR},{"Spectrum Cycle",SP|BR},{"Rainbow Wave",SP|BR|RND}});
    // Device B: few modes, static auto-saves, no direct
    TestController b({{"Static",MS|AS},{"Color Cycle",SP}});
    // Device C: nothing usable for static colour except per-led custom
    TestController c({{"Custom",PL},{"Wave",MS|SP}});

    int r;
    assert(TrapShackLighting::FindMode(&a, EFFECT_STATIC, &r) == 2 && r == EFFECT_STATIC);     // hardware Static preferred over Direct
    assert(TrapShackLighting::FindMode(&b, EFFECT_STATIC, &r) == 0 && r == EFFECT_STATIC);
    assert(TrapShackLighting::FindMode(&b, EFFECT_RAINBOW, &r) == 1 && r == EFFECT_SPECTRUM);   // rainbow -> colour cycle
    assert(TrapShackLighting::FindMode(&b, EFFECT_FLASH, &r) == 0 && r == EFFECT_STATIC);       // flash -> breathing -> static
    assert(TrapShackLighting::FindMode(&b, EFFECT_OFF, &r) == 0 && r == EFFECT_STATIC);         // off -> static black
    assert(TrapShackLighting::FindMode(&c, EFFECT_COMET, &r) == 0 && r == EFFECT_STATIC);       // a rainbow "Wave" is not a comet
    assert(TrapShackLighting::FindMode(&c, EFFECT_RAINBOW, &r) == 1 && r == EFFECT_RAINBOW);    // "Wave" is a rainbow wave
    assert(TrapShackLighting::FindMode(&c, EFFECT_FIRE, &r) == 0 && r == EFFECT_STATIC);        // scenes fall back to a built-in effect
    assert(TrapShackLighting::FindMode(&c, EFFECT_SPECTRUM, &r) == 0 && r == EFFECT_STATIC);
    assert(TrapShackLighting::FindMode(&a, EFFECT_OFF, &r) == 1 && r == EFFECT_OFF);

    std::vector<RGBController*> all = {&a,&b,&c};
    assert(TrapShackLighting::NativeSupportCount(all, EFFECT_STATIC) == 3);
    assert(TrapShackLighting::NativeSupportCount(all, EFFECT_BREATHING) == 1);

    // Apply static at 50% on A: hardware Static, mode colour, brightness via the device
    TrapShackLightingState st; st.effect = EFFECT_STATIC; st.color = ToRGBColor(200,100,50); st.brightness = 50;
    TrapShackLighting::Apply(&a, st, TrapShackLighting::APPLY_FINAL);
    assert(a.GetActiveMode() == 2);
    assert(a.GetModeColorMode(2) == MODE_COLORS_MODE_SPECIFIC);
    assert(a.GetModeColor(2,0) == ToRGBColor(200,100,50) && a.GetModeBrightness(2) == 127);
    wait_ms(50);
    assert(a.mode_writes >= 1);

    // Direct-only device: per-LED colour scaled by brightness
    TestController d({{"Direct",PL},{"Off",0}});
    TrapShackLighting::Apply(&d, st, TrapShackLighting::APPLY_FINAL);
    assert(d.GetActiveMode() == 0);
    assert(d.GetColor(0) == ToRGBColor(100,50,25));
    wait_ms(50);
    assert(d.mode_writes >= 1 && d.led_writes >= 1);

    // Breathing on A: mode specific colour, brightness via device param, speed mapped
    st.effect = EFFECT_BREATHING; st.brightness = 100; st.speed = 100;
    TrapShackLighting::Apply(&a, st, TrapShackLighting::APPLY_FINAL);
    assert(a.GetActiveMode() == 3);
    assert(a.GetModeColor(3,0) == ToRGBColor(200,100,50));
    assert(a.GetModeSpeed(3) == 4 && a.GetModeBrightness(3) == 255);
    assert(a.GetModeColorMode(3) == MODE_COLORS_MODE_SPECIFIC);

    // Rainbow on A uses random colours
    st.effect = EFFECT_RAINBOW;
    TrapShackLighting::Apply(&a, st, TrapShackLighting::APPLY_FINAL);
    assert(a.GetActiveMode() == 5 && a.GetModeColorMode(5) == MODE_COLORS_RANDOM);

    // Live drag must skip auto-saving modes, final must write them
    st.effect = EFFECT_STATIC;
    int before = b.GetActiveMode();
    b.SetModeColor(0,0,0);
    TrapShackLighting::Apply(&b, st, TrapShackLighting::APPLY_LIVE);
    assert(b.GetModeColor(0,0) == 0);
    TrapShackLighting::Apply(&b, st, TrapShackLighting::APPLY_FINAL);
    assert(b.GetModeColor(0,0) == ToRGBColor(200,100,50) && b.GetActiveMode() == 0);
    (void)before;

    // Off on B falls back to static black
    st.effect = EFFECT_OFF;
    TrapShackLighting::Apply(&b, st, TrapShackLighting::APPLY_FINAL);
    assert(b.GetModeColor(0,0) == 0);

    // Finding a device: it blinks, then is exactly as it was
    TestController f({{"Direct",PL},{"Static",MS|BR},{"Breathing",MS|SP|BR}});
    assert(TrapShackBlink::Mode(&f) == 0 && TrapShackBlink::Mode(&a) == 0);
    assert(TrapShackBlink::Mode(&b) == -1);                         // its static would be written to the device's memory
    TestController g({{"Static",MS|BR},{"Wave",SP}});
    assert(TrapShackBlink::Mode(&g) == 0);
    TestController h({{"Wave",SP}});
    assert(TrapShackBlink::Mode(&h) == -1);

    for(unsigned int led = 0; led < 4; led++) f.SetColor(led, ToRGBColor(led, 20, 30));
    f.SetModeColor(2, 0, ToRGBColor(9,8,7));
    f.SetActiveMode(2);
    {
        TrapShackBlink blink(&f);
        blink.Show(true);
        assert(f.GetActiveMode() == 0 && f.GetColor(3) == ToRGBColor(255,255,255));
        blink.Show(false);
        assert(f.GetColor(3) == ToRGBColor(0,0,0));
        blink.PutBack();
    }
    assert(f.GetActiveMode() == 2 && f.GetModeColor(2,0) == ToRGBColor(9,8,7) && f.GetColor(3) == ToRGBColor(3,20,30));

    g.SetModeColor(0, 0, ToRGBColor(1,2,3));
    g.SetModeBrightness(0, 40);
    g.SetActiveMode(0);
    {
        TrapShackBlink blink(&g);
        blink.Show(true);
        assert(g.GetModeColor(0,0) == ToRGBColor(255,255,255) && g.GetModeBrightness(0) == 255);
        wait_ms(30);
        int writes = g.mode_writes;
        blink.Show(false);
        assert(g.GetModeColor(0,0) == ToRGBColor(0,0,0));
        wait_ms(30);
        assert(g.mode_writes > writes);
        blink.PutBack();
    }
    assert(g.GetActiveMode() == 0 && g.GetModeColor(0,0) == ToRGBColor(1,2,3) && g.GetModeBrightness(0) == 40);

    // Lights off: a device with its own colors goes dark, and is then exactly as it was, also after the app was closed
    {
        TrapShackLightingState off; off.effect = EFFECT_OFF;

        for(unsigned int led = 0; led < 4; led++) f.SetColor(led, ToRGBColor(led, 50, 60));
        f.SetActiveMode(0);
        const std::string painted = TrapShackKept::Of(&f);
        TrapShackLighting::Apply(&f, off, TrapShackLighting::APPLY_FINAL);
        assert(f.GetActiveMode() == 1 && f.GetModeColor(1,0) == 0);
        f.SetAllColors(0);
        TrapShackKept::PutBack(painted, &f);
        assert(f.GetActiveMode() == 0 && f.GetColor(0) == ToRGBColor(0,50,60) && f.GetColor(3) == ToRGBColor(3,50,60));

        g.SetModeColor(0, 0, ToRGBColor(4,5,6));
        g.SetModeBrightness(0, 77);
        g.SetActiveMode(0);
        const std::string still = TrapShackKept::Of(&g);
        TrapShackLighting::Apply(&g, off, TrapShackLighting::APPLY_FINAL);
        assert(g.GetModeColor(0,0) == 0 && g.GetModeBrightness(0) == 255);
        TrapShackKept::PutBack(still, &g);
        assert(g.GetModeColor(0,0) == ToRGBColor(4,5,6) && g.GetModeBrightness(0) == 77);

        // The settings of another device, or none at all, change nothing
        TrapShackKept::PutBack(TrapShackKept::Of(&a), &h);
        TrapShackKept::PutBack("", &g);
        TrapShackKept::PutBack("{\"mode\":\"Static\",\"colors\":\"red\"}", &g);
        assert(h.GetActiveMode() == 0 && g.GetModeColor(0,0) == ToRGBColor(4,5,6) && g.GetModeBrightness(0) == 77);
    }

    // A second color reaches a device's own effect where that has room for two, and only then
    {
        TrapShackLightingState two; two.effect = EFFECT_BREATHING; two.color = ToRGBColor(255,0,0); two.two_colors = true; two.second = ToRGBColor(0,0,255);
        struct Single : TestController { Single() : TestController({{"Breathing",MODE_FLAG_HAS_MODE_SPECIFIC_COLOR}}) { modes[0].colors_max = 1; } };
        TestController pair({{"Breathing",MS}});
        Single single;
        TrapShackLighting::Apply(&pair, two, TrapShackLighting::APPLY_FINAL);
        TrapShackLighting::Apply(&single, two, TrapShackLighting::APPLY_FINAL);
        assert(pair.GetModeColorsCount(0) == 2 && pair.GetModeColor(0,0) == ToRGBColor(255,0,0) && pair.GetModeColor(0,1) == ToRGBColor(0,0,255));
        assert(single.GetModeColorsCount(0) == 1 && single.GetModeColor(0,0) == ToRGBColor(255,0,0));
        // Two alike are still two: a device that goes by whether they differ would fade to dark
        two.second = two.color;
        TrapShackLighting::Apply(&pair, two, TrapShackLighting::APPLY_FINAL);
        assert(pair.GetModeColor(0,0) == ToRGBColor(255,0,0) && pair.GetModeColor(0,1) == ToRGBColor(255,0,1));
        two.two_colors = false;
        TrapShackLighting::Apply(&pair, two, TrapShackLighting::APPLY_FINAL);
        assert(pair.GetModeColor(0,0) == pair.GetModeColor(0,1));
    }

    // Event-driven thread: burst of updates coalesces, idle thread does not spin
    int mw = a.mode_writes;
    for(int i=0;i<1000;i++) a.UpdateMode();
    wait_ms(100);
    int delta = a.mode_writes - mw;
    assert(delta >= 1 && delta < 1000);
    mw = a.mode_writes;
    wait_ms(700);   // longer than the 500ms safety tick: no spurious writes
    assert(a.mode_writes == mw);
    a.UpdateLEDs(); wait_ms(30);
    printf("engine tests passed (coalesced %d mode writes from 1000 requests)\n", delta);
    return 0;
}
