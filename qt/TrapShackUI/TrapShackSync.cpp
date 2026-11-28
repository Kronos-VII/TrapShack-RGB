/*---------------------------------------------------------*\
| TrapShackSync.cpp                                         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>
#include "DetectionManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "TrapShackSync.h"

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace TrapShackSync
{

namespace
{
    const double PI = 3.14159265358979;

    double Lerp(double a, double b, double t)
    {
        return(a + (b - a) * t);
    }

    double Frac(double v)
    {
        return(v - std::floor(v));
    }

    RGBColor Scale(RGBColor c, double k)
    {
        k = (std::max)(0.0, (std::min)(1.0, k));
        return(ToRGBColor((unsigned char)std::lround(RGBGetRValue(c) * k),
                          (unsigned char)std::lround(RGBGetGValue(c) * k),
                          (unsigned char)std::lround(RGBGetBValue(c) * k)));
    }

    RGBColor Hue(double h)
    {
        h = Frac(h) * 6.0;
        int    sector = (int)h;
        double f      = h - sector;
        unsigned char up   = (unsigned char)std::lround(255.0 * f);
        unsigned char down = (unsigned char)std::lround(255.0 * (1.0 - f));

        switch(sector)
        {
            case 0:  return(ToRGBColor(255,  up,   0));
            case 1:  return(ToRGBColor(down, 255,  0));
            case 2:  return(ToRGBColor(0,    255,  up));
            case 3:  return(ToRGBColor(0,    down, 255));
            case 4:  return(ToRGBColor(up,   0,    255));
            default: return(ToRGBColor(255,  0,    down));
        }
    }

    uint32_t Hash(uint32_t x)
    {
        x ^= x >> 16;
        x *= 0x7feb352dU;
        x ^= x >> 15;
        x *= 0x846ca68bU;
        x ^= x >> 16;
        return(x);
    }

    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return((char)std::tolower(c)); });
        return(s);
    }
}

/*---------------------------------------------------------*\
| Config                                                    |
\*---------------------------------------------------------*/
Config ConfigFromJson(const json& j)
{
    Config config;

    if(!j.is_object())
    {
        return(config);
    }

    config.enabled              = j.value("enabled", false);
    config.state.effect         = TrapShackLighting::EffectFromKey(j.value("effect", std::string("static")));
    config.state.color          = (RGBColor)j.value("color", (unsigned int)ToRGBColor(0xFF, 0x00, 0x00));
    config.state.brightness     = (std::max)(0, (std::min)(100, j.value("brightness", 100)));
    config.state.speed          = (std::max)(0, (std::min)(100, j.value("speed", 50)));

    if(j.contains("excluded") && j["excluded"].is_array())
    {
        for(const json& key : j["excluded"])
        {
            if(key.is_string())
            {
                config.excluded.push_back(key.get<std::string>());
            }
        }
    }

    return(config);
}

json ConfigToJson(const Config& config)
{
    json j;
    j["enabled"]    = config.enabled;
    j["effect"]     = TrapShackLighting::Effect(config.state.effect).key;
    j["color"]      = (unsigned int)config.state.color;
    j["brightness"] = config.state.brightness;
    j["speed"]      = config.state.speed;
    j["excluded"]   = config.excluded;
    return(j);
}

bool IsAnimated(int effect)
{
    switch(effect)
    {
        case EFFECT_BREATHING:
        case EFFECT_FLASH:
        case EFFECT_SPECTRUM:
        case EFFECT_RAINBOW:
        case EFFECT_COMET:
        case EFFECT_STARLIGHT:
            return(true);
        default:
            return(false);
    }
}

bool IsActive(const Config& config)
{
    return(config.enabled && IsAnimated(config.state.effect));
}

/*---------------------------------------------------------*\
| Only a mode literally called "Direct" is used: it is the  |
| volatile per-LED mode. Per-LED modes that save to device  |
| memory would wear the flash out at 20 updates a second.   |
\*---------------------------------------------------------*/
int DirectMode(RGBController* controller)
{
    unsigned int count = controller->GetModeCount();

    for(unsigned int i = 0; i < count; i++)
    {
        unsigned int flags = controller->GetModeFlags(i);

        if(Lower(controller->GetModeName(i)) == "direct"
        && (flags & MODE_FLAG_HAS_PER_LED_COLOR)
        && !(flags & MODE_FLAG_AUTOMATIC_SAVE))
        {
            return((int)i);
        }
    }

    return(-1);
}

bool Handles(RGBController* controller)
{
    /*-----------------------------------------------------*\
    | Lian Li wireless devices play uploaded loops; they    |
    | cannot be streamed to and keep their own effect.      |
    \*-----------------------------------------------------*/
    if(controller->GetLocation().rfind("Lian Li Wireless", 0) == 0)
    {
        return(false);
    }

    return(controller->GetLEDCount() > 0 && DirectMode(controller) >= 0);
}

/*---------------------------------------------------------*\
| Frame maths. Periods match the effects uploaded to Lian   |
| Li wireless devices so everything runs at the same pace.  |
\*---------------------------------------------------------*/
RGBColor LedColor(const TrapShackLightingState& state, double t, unsigned int device_index, unsigned int led_index, float position)
{
    const double s      = (std::max)(0, (std::min)(100, state.speed)) / 100.0;
    const double bright = (std::max)(0, (std::min)(100, state.brightness)) / 100.0;
    const RGBColor base = state.color;

    switch(state.effect)
    {
        case EFFECT_BREATHING:
        {
            double period = Lerp(7.0, 1.6, s);
            double k      = 0.5 - 0.5 * std::cos(2.0 * PI * Frac(t / period));
            return(Scale(base, bright * k * k));
        }

        case EFFECT_FLASH:
        {
            double half = Lerp(1.0, 0.18, s);
            return(Frac(t / (2.0 * half)) < 0.5 ? Scale(base, bright) : ToRGBColor(0, 0, 0));
        }

        case EFFECT_SPECTRUM:
        {
            double period = Lerp(24.0, 3.0, s);
            return(Scale(Hue(t / period), bright));
        }

        case EFFECT_RAINBOW:
        {
            double period = Lerp(9.0, 1.5, s);
            return(Scale(Hue(position + device_index * 0.15 - t / period), bright));
        }

        case EFFECT_COMET:
        {
            double period = Lerp(3.2, 0.7, s);
            double tail   = 0.38;
            double d      = Frac(t / period + device_index * 0.18 - position);
            double k      = (d < tail) ? (1.0 - d / tail) : 0.0;
            return(Scale(base, bright * k * k));
        }

        case EFFECT_STARLIGHT:
        {
            const unsigned int frames   = 64;
            double             interval = Lerp(0.090, 0.030, s);
            unsigned int       f        = (unsigned int)std::floor(t / interval) % frames;
            uint32_t           h        = Hash((device_index * 7919u + led_index) * 2654435761u + 17u);
            unsigned int       period   = (h & 1) ? frames : frames / 2;
            unsigned int       start    = (h >> 8) % period;
            double             x        = (double)((f + period - start) % period) / period;
            double             spark    = (x < 0.35) ? std::sin(PI * x / 0.35) : 0.0;
            double             k        = 0.06 + 0.94 * spark * spark * spark;
            return(Scale(base, bright * k));
        }

        default:
            return(Scale(base, bright));
    }
}

/*---------------------------------------------------------*\
| Engine                                                    |
\*---------------------------------------------------------*/
namespace
{
    struct Target
    {
        RGBController*          controller;
        int                     direct_mode;
        bool                    slow_bus;
        std::vector<float>      positions;
        std::vector<RGBColor>   last;
    };

    std::mutex              engine_mutex;
    std::condition_variable engine_cv;
    Config                  config;
    bool                    list_dirty      = true;
    unsigned int            generation      = 0;
    std::vector<Target>     targets;
    bool                    started         = false;

    void ReadConfig()
    {
        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings == nullptr)
        {
            return;
        }

        Config fresh = ConfigFromJson(settings->GetSettings(SETTINGS_KEY));

        std::lock_guard<std::mutex> lock(engine_mutex);

        bool was_active = IsActive(config);
        bool excluded_changed = fresh.excluded != config.excluded;

        config = fresh;

        if(excluded_changed || was_active != IsActive(config))
        {
            list_dirty = true;
        }

        generation++;
        engine_cv.notify_all();
    }

    /*-----------------------------------------------------*\
    | Settings callbacks run with the settings callback     |
    | lock held: read only, never write settings here.      |
    \*-----------------------------------------------------*/
    void SettingsChanged(void*, unsigned int reason)
    {
        if(reason != SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED || ResourceManager::get()->IsLocalClient())
        {
            return;
        }

        ReadConfig();
    }

    /*-----------------------------------------------------*\
    | Device list changes. Runs before controllers are      |
    | deleted, and waits for any frame in progress, so the  |
    | engine never touches a deleted device.                |
    \*-----------------------------------------------------*/
    void DetectionChanged(void*, unsigned int reason)
    {
        switch(reason)
        {
            case DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_REGISTERED:
            case DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_UNREGISTERED:
            case DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_LIST_CLEARED:
            case DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE:
            {
                std::lock_guard<std::mutex> lock(engine_mutex);
                targets.clear();
                list_dirty = true;
                engine_cv.notify_all();
                break;
            }
            default:
                break;
        }
    }

    /*-----------------------------------------------------*\
    | Rebuild the device list. Caller holds engine_mutex.   |
    \*-----------------------------------------------------*/
    void RebuildTargets()
    {
        targets.clear();
        list_dirty = false;

        if(!IsActive(config))
        {
            return;
        }

        DetectionManager* dm = DetectionManager::get();
        std::vector<RGBController*> all;

        dm->LockRGBControllers();
        all = dm->GetRGBControllers();
        dm->UnlockRGBControllers();

        std::vector<std::pair<std::string, RGBController*>> sorted;

        for(RGBController* controller : all)
        {
            if(!(controller->GetFlags() & CONTROLLER_FLAG_LOCAL) || !Handles(controller))
            {
                continue;
            }

            std::string key = TrapShackLighting::ControllerKey(controller);

            if(std::find(config.excluded.begin(), config.excluded.end(), key) != config.excluded.end())
            {
                continue;
            }

            sorted.push_back({ key, controller });
        }

        std::sort(sorted.begin(), sorted.end(), [](const std::pair<std::string, RGBController*>& a, const std::pair<std::string, RGBController*>& b)
        {
            return(a.first < b.first);
        });

        for(const std::pair<std::string, RGBController*>& entry : sorted)
        {
            RGBController* controller = entry.second;
            Target         target;

            target.controller   = controller;
            target.direct_mode  = DirectMode(controller);
            target.slow_bus     = controller->GetLocation().rfind("I2C", 0) == 0;
            target.positions.assign(controller->GetLEDCount(), 0.0f);

            /*---------------------------------------------*\
            | Position of each LED within its zone, so a    |
            | rainbow spans every fan, stick or strip       |
            \*---------------------------------------------*/
            unsigned int zones = controller->GetZoneCount();
            for(unsigned int z = 0; z < zones; z++)
            {
                unsigned int start = controller->GetZoneStartIndex(z);
                unsigned int count = controller->GetZoneLEDsCount(z);

                for(unsigned int i = 0; i < count && start + i < target.positions.size(); i++)
                {
                    target.positions[start + i] = (count > 0) ? (float)i / (float)count : 0.0f;
                }
            }

            targets.push_back(target);
        }

        LOG_INFO("[TrapShack Sync] Driving %u device(s) in sync", (unsigned int)targets.size());
    }

    void EngineThread()
    {
        Clock::time_point epoch       = Clock::now();
        Clock::time_point next_frame  = epoch;
        Clock::time_point next_full   = epoch;
        unsigned long     frame_count = 0;

        std::unique_lock<std::mutex> lock(engine_mutex);

        while(true)
        {
            if(list_dirty)
            {
                RebuildTargets();
            }

            /*---------------------------------------------*\
            | Nothing to animate: sleep until something     |
            | changes. Zero CPU.                            |
            \*---------------------------------------------*/
            if(!IsActive(config) || targets.empty())
            {
                engine_cv.wait(lock, []() { return(list_dirty); });
                next_frame = Clock::now();
                continue;
            }

            Clock::time_point now  = Clock::now();
            double            t    = std::chrono::duration<double>(now - epoch).count();
            bool              full = now >= next_full;

            if(full)
            {
                next_full = now + std::chrono::seconds(2);
            }

            for(unsigned int d = 0; d < targets.size(); d++)
            {
                Target& target = targets[d];

                if(target.slow_bus && (frame_count % SLOW_BUS_DIVIDER) != 0 && !full)
                {
                    continue;
                }

                RGBController* controller = target.controller;

                /*-----------------------------------------*\
                | Put the device in Direct mode (and heal   |
                | it if something switched it away)         |
                \*-----------------------------------------*/
                if(controller->GetActiveMode() != target.direct_mode)
                {
                    controller->SetActiveMode(target.direct_mode);
                    controller->UpdateMode();
                    full = true;
                }

                unsigned int count = (unsigned int)target.positions.size();
                if(controller->GetLEDCount() != count)
                {
                    list_dirty = true;
                    continue;
                }

                bool changed = full || target.last.size() != count;
                target.last.resize(count);

                for(unsigned int i = 0; i < count; i++)
                {
                    RGBColor c = LedColor(config.state, t, d, i, target.positions[i]);
                    if(c != target.last[i])
                    {
                        target.last[i] = c;
                        changed = true;
                    }
                }

                /*-----------------------------------------*\
                | Only write when the frame changed. The    |
                | device thread coalesces, so a slow device |
                | just skips frames instead of queueing.    |
                \*-----------------------------------------*/
                if(changed)
                {
                    for(unsigned int i = 0; i < count; i++)
                    {
                        controller->SetColor(i, target.last[i]);
                    }
                    controller->UpdateLEDs();
                }
            }

            frame_count++;
            next_frame += std::chrono::milliseconds(FRAME_MS);

            if(next_frame < Clock::now())
            {
                next_frame = Clock::now() + std::chrono::milliseconds(FRAME_MS);
            }

            engine_cv.wait_until(lock, next_frame, []() { return(list_dirty); });
        }
    }
}

void Start()
{
    {
        std::lock_guard<std::mutex> lock(engine_mutex);
        if(started)
        {
            return;
        }
        started = true;
    }

    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
    if(settings != nullptr)
    {
        settings->RegisterSettingsManagerCallback(SettingsChanged, nullptr);
    }

    DetectionManager::get()->RegisterDetectionCallback(DetectionChanged, nullptr);

    ReadConfig();

    /*-----------------------------------------------------*\
    | Lives for the whole process; the OS ends it on exit   |
    \*-----------------------------------------------------*/
    std::thread(EngineThread).detach();
}

}
