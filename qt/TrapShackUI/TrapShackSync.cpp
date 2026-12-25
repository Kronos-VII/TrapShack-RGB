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

    double Smooth(double x)
    {
        return(x * x * (3.0 - 2.0 * x));
    }

    /*-----------------------------------------------------*\
    | Smooth 1D value noise in [0,1]                        |
    \*-----------------------------------------------------*/
    double Noise(double x)
    {
        double   i = std::floor(x);
        uint32_t a = Hash((uint32_t)(int64_t)i * 747796405u + 2891336453u);
        uint32_t b = Hash((uint32_t)((int64_t)i + 1) * 747796405u + 2891336453u);
        return(Lerp((a & 0xFFFF) / 65535.0, (b & 0xFFFF) / 65535.0, Smooth(x - i)));
    }

    RGBColor Mix(RGBColor a, RGBColor b, double k)
    {
        k = (std::max)(0.0, (std::min)(1.0, k));
        return(ToRGBColor((unsigned char)std::lround(Lerp(RGBGetRValue(a), RGBGetRValue(b), k)),
                          (unsigned char)std::lround(Lerp(RGBGetGValue(a), RGBGetGValue(b), k)),
                          (unsigned char)std::lround(Lerp(RGBGetBValue(a), RGBGetBValue(b), k))));
    }

    /*-----------------------------------------------------*\
    | Looping palette: x wraps around the colour stops.     |
    | Colours are LED-true (no white mixed in) so they stay |
    | rich on real hardware.                                |
    \*-----------------------------------------------------*/
    RGBColor Palette(const RGBColor* stops, unsigned int count, double x)
    {
        double       f = Frac(x) * count;
        unsigned int i = (unsigned int)f % count;
        return(Mix(stops[i], stops[(i + 1) % count], Smooth(f - std::floor(f))));
    }

    double Pulse(double x, double centre, double width)
    {
        double d = (x - centre) / width;
        return(std::exp(-d * d));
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
    config.fill_in              = j.value("fill_in", true);
    config.state.effect         = TrapShackLighting::EffectFromKey(j.value("effect", std::string("static")));
    config.state.color          = (RGBColor)j.value("color", (unsigned int)ToRGBColor(0xFF, 0x00, 0x00));
    config.state.brightness     = (std::max)(0, (std::min)(100, j.value("brightness", 100)));
    config.state.speed          = (std::max)(0, (std::min)(100, j.value("speed", 50)));
    config.state.reverse        = j.value("reverse", false);
    config.state.two_colors     = j.value("two_colors", false);
    config.state.second         = (RGBColor)j.value("second", (unsigned int)config.state.second);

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
    j["fill_in"]    = config.fill_in;
    j["effect"]     = TrapShackLighting::Effect(config.state.effect).key;
    j["color"]      = (unsigned int)config.state.color;
    j["brightness"] = config.state.brightness;
    j["speed"]      = config.state.speed;
    j["reverse"]    = config.state.reverse;
    j["two_colors"] = config.state.two_colors;
    j["second"]     = (unsigned int)config.state.second;
    j["excluded"]   = config.excluded;
    return(j);
}

bool IsAnimated(int effect)
{
    /* Read off the list of effects, so a new one can't be left out: what has a speed moves */
    return(TrapShackLighting::Effect(effect).uses_speed);
}

/*---------------------------------------------------------*\
| The engine wakes for any moving effect; which devices it  |
| draws is decided per device by Drives()                   |
\*---------------------------------------------------------*/
bool IsActive(const Config& config)
{
    return(IsAnimated(config.state.effect));
}

bool IsNative(RGBController* controller, int effect)
{
    int resolved = -1;

    return((TrapShackLighting::FindMode(controller, effect, &resolved) >= 0) && (resolved == effect));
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

bool Drives(RGBController* controller, const Config& config)
{
    int effect = config.state.effect;

    if(!IsAnimated(effect) || !Handles(controller))
    {
        return(false);
    }

    std::string key = TrapShackLighting::ControllerKey(controller);

    if(std::find(config.excluded.begin(), config.excluded.end(), key) != config.excluded.end())
    {
        return(false);
    }

    if(config.enabled)
    {
        return(true);
    }

    /* A device's own effects have one color */
    if(config.state.two_colors && TrapShackLighting::TakesSecond(effect))
    {
        return(true);
    }

    /*-----------------------------------------------------*\
    | Built-in effects cost the PC nothing: use them when   |
    | the device has this one. Scenes have no built-in      |
    | version, so they are always drawn.                    |
    \*-----------------------------------------------------*/
    if(IsNative(controller, effect))
    {
        return(false);
    }

    /*-----------------------------------------------------*\
    | A scene only has its own name as a candidate, which   |
    | just loop-playing devices (Lian Li wireless) offer   |
    \*-----------------------------------------------------*/
    const TrapShackEffect& e = TrapShackLighting::Effect(effect);
    bool scene = e.candidates.empty() || (e.candidates.size() == 1 && e.candidates[0] == "TrapShack " + e.name);
    return(config.fill_in || scene);
}

/*---------------------------------------------------------*\
| Frame maths. Periods match the effects uploaded to Lian   |
| Li wireless devices so everything runs at the same pace.  |
\*---------------------------------------------------------*/
RGBColor LedColor(const TrapShackLightingState& state, double t, unsigned int device_index, unsigned int led_index, float position)
{
    /*-----------------------------------------------------*\
    | Two colors: how bright the effect is in plain white   |
    | says how far a light is from the second to the first. |
    | Gradient runs between two colors as it is             |
    \*-----------------------------------------------------*/
    if(state.two_colors && TrapShackLighting::TakesSecond(state.effect) && (state.effect != EFFECT_GRADIENT))
    {
        TrapShackLightingState shape = state;
        shape.two_colors = false;
        shape.color      = ToRGBColor(0xFF, 0xFF, 0xFF);
        shape.brightness = 100;

        const double lit = RGBGetRValue(LedColor(shape, t, device_index, led_index, position)) / 255.0;
        return(Scale(Mix(state.second, state.color, lit), (std::max)(0, (std::min)(100, state.brightness)) / 100.0));
    }

    const double s      = (std::max)(0, (std::min)(100, state.speed)) / 100.0;
    const double bright = (std::max)(0, (std::min)(100, state.brightness)) / 100.0;
    const RGBColor base = state.color;
    const bool     back = state.reverse && TrapShackLighting::HasDirection(state.effect);

    /* The other way: the same effect seen from the far end of the LEDs */
    if(back)
    {
        position = 1.0f - position;
    }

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
            /*---------------------------------------------*\
            | One full, even rainbow round each ring that   |
            | rolls smoothly, fans a touch apart, like      |
            | L-Connect's Rainbow. Fully saturated, with    |
            | the yellow and cyan softened so no band looks |
            | brighter than the rest                        |
            \*---------------------------------------------*/
            double period = Lerp(9.0, 1.5, s);
            double h      = Frac(position + device_index * 0.12 - t / period);
            RGBColor c    = Hue(h);
            double sec    = std::fabs(Frac(h * 3.0) * 2.0 - 1.0);
            return(Scale(c, bright * (0.82 + 0.18 * sec)));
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

        case EFFECT_HEARTBEAT:
        {
            double period = Lerp(1.9, 0.75, s);
            double x      = Frac(t / period);
            double k      = (std::max)(Pulse(x, 0.10, 0.045), 0.62 * Pulse(x, 0.30, 0.055));
            return(Scale(base, bright * (0.04 + 0.96 * k)));
        }

        case EFFECT_WAVE:
        {
            double period = Lerp(4.5, 0.9, s);
            double k      = 0.5 + 0.5 * std::sin(2.0 * PI * (position - t / period + device_index * 0.15));
            return(Scale(base, bright * (0.05 + 0.95 * k * k)));
        }

        case EFFECT_SCANNER:
        {
            double period = Lerp(3.4, 0.9, s);
            double x      = Frac(t / period + device_index * 0.11);
            double head   = (x < 0.5) ? (x * 2.0) : (2.0 - x * 2.0);
            double d      = std::fabs(position - head);
            double k      = (std::max)(0.0, 1.0 - d / 0.22);
            return(Scale(base, bright * (0.03 + 0.97 * k * k * k)));
        }

        case EFFECT_RIPPLE:
        {
            /*---------------------------------------------*\
            | Pulses leave the middle of each device and    |
            | spread to both ends, fading as they go, the   |
            | next one following before the last has gone  |
            \*---------------------------------------------*/
            double period = Lerp(3.0, 0.8, s);
            double front  = Frac(t / period + device_index * 0.21);
            double from   = std::fabs(position - 0.5) * 2.0;
            double k      = 0.0;
            for(double lag : { 0.0, 0.5 })
            {
                double f    = Frac(front + lag);
                double d    = std::fabs(from - f);
                double ring = (std::max)(0.0, 1.0 - d / 0.22);
                k           = (std::max)(k, ring * ring * (1.0 - 0.6 * f));
            }
            return(Scale(base, bright * (0.04 + 0.96 * k)));
        }

        case EFFECT_AURORA:
        {
            /*---------------------------------------------*\
            | Curtains of northern light: green into teal,  |
            | sky blue and violet, drifting slowly with     |
            | soft brightness rolling through. It never     |
            | drops to dark, so the fans always glow        |
            \*---------------------------------------------*/
            static const RGBColor stops[] = { ToRGBColor(0x00, 0xFF, 0x60), ToRGBColor(0x00, 0xF0, 0xB8),
                                              ToRGBColor(0x00, 0xA8, 0xFF), ToRGBColor(0x60, 0x30, 0xFF),
                                              ToRGBColor(0xB0, 0x00, 0xFF), ToRGBColor(0x20, 0x70, 0xFF),
                                              ToRGBColor(0x00, 0xE8, 0x90) };
            double rate  = Lerp(0.25, 2.2, s);
            double drift = position * 0.9 + device_index * 0.23 + t * 0.035 * rate;
            double fold  = Noise(position * 1.8 + t * 0.10 * rate + device_index * 1.7) - 0.5;
            double lum   = Noise(position * 3.2 - t * 0.28 * rate + device_index * 3.1 + 40.0);
            double shim  = 0.5 + 0.5 * std::sin(2.0 * PI * (position * 2.0 - t * 0.15 * rate));
            RGBColor c   = Palette(stops, 7, drift + fold * 0.45);
            return(Scale(c, bright * (0.50 + 0.38 * lum + 0.12 * shim)));
        }

        case EFFECT_FIRE:
        {
            static const RGBColor stops[] = { ToRGBColor(0x60, 0x00, 0x00), ToRGBColor(0xFF, 0x08, 0x00),
                                              ToRGBColor(0xFF, 0x40, 0x00), ToRGBColor(0xFF, 0x90, 0x00) };
            double rate  = Lerp(0.5, 2.5, s);
            double flick = Noise(led_index * 0.83 + device_index * 13.0 + t * 7.0 * rate);
            double swell = Noise(position * 3.0 + device_index * 5.0 + t * 1.6 * rate + 90.0);
            double heat  = (std::min)(1.0, 0.55 * flick + 0.55 * swell);
            double f     = heat * 3.0;
            unsigned int i = (std::min)(2u, (unsigned int)f);
            return(Scale(Mix(stops[i], stops[i + 1], f - i), bright * (0.35 + 0.65 * heat)));
        }

        case EFFECT_OCEAN:
        {
            static const RGBColor stops[] = { ToRGBColor(0x00, 0x10, 0xFF), ToRGBColor(0x00, 0x60, 0xFF),
                                              ToRGBColor(0x00, 0xC0, 0xFF), ToRGBColor(0x00, 0xFF, 0xC0),
                                              ToRGBColor(0x00, 0x40, 0xFF) };
            double rate = Lerp(0.25, 2.0, s);
            double x    = position * 1.3 - t * 0.10 * rate + device_index * 0.21;
            double swell = 0.5 + 0.5 * std::sin(2.0 * PI * (position * 1.7 - t * 0.22 * rate + device_index * 0.3));
            return(Scale(Palette(stops, 5, x), bright * (0.45 + 0.55 * swell)));
        }

        case EFFECT_NEON:
        {
            static const RGBColor stops[] = { ToRGBColor(0xFF, 0x00, 0x80), ToRGBColor(0x90, 0x00, 0xFF),
                                              ToRGBColor(0x00, 0x90, 0xFF), ToRGBColor(0x00, 0xFF, 0xE0),
                                              ToRGBColor(0x60, 0x00, 0xFF) };
            double rate = Lerp(0.2, 2.0, s);
            return(Scale(Palette(stops, 5, position * 0.9 + t * 0.09 * rate + device_index * 0.12), bright));
        }

        case EFFECT_SUNSET:
        {
            static const RGBColor stops[] = { ToRGBColor(0xFF, 0x18, 0x00), ToRGBColor(0xFF, 0x60, 0x00),
                                              ToRGBColor(0xFF, 0x00, 0x50), ToRGBColor(0x90, 0x00, 0xC0),
                                              ToRGBColor(0xFF, 0x00, 0x20) };
            double rate = Lerp(0.15, 1.6, s);
            return(Scale(Palette(stops, 5, position * 0.7 + t * 0.06 * rate + device_index * 0.1), bright));
        }

        case EFFECT_GALAXY:
        {
            /*---------------------------------------------*\
            | Nebula clouds of indigo, violet and pink      |
            | drift past, with stars that flare and fade    |
            \*---------------------------------------------*/
            static const RGBColor stops[] = { ToRGBColor(0x28, 0x10, 0xFF), ToRGBColor(0x80, 0x00, 0xFF),
                                              ToRGBColor(0xE0, 0x00, 0xB0), ToRGBColor(0x60, 0x00, 0xE0),
                                              ToRGBColor(0x10, 0x40, 0xFF) };
            double   rate  = Lerp(0.25, 2.0, s);
            double   cloud = Noise(position * 2.6 + t * 0.09 * rate + device_index * 2.3);
            RGBColor sky   = Palette(stops, 5, position * 0.8 + t * 0.04 * rate + device_index * 0.17 + cloud * 0.4);
            uint32_t h     = Hash((device_index * 7919u + led_index) * 2654435761u + 91u);
            double   phase = Frac(t * rate * (0.18 + (h & 0xFF) / 1100.0) + ((h >> 8) & 0xFFFF) / 65535.0);
            double   spark = (phase < 0.18) ? std::sin(PI * phase / 0.18) : 0.0;
            spark = spark * spark * spark;
            return(Scale(Mix(Scale(sky, 0.40 + 0.35 * cloud), ToRGBColor(0xFF, 0xE0, 0xFF), spark), bright));
        }

        case EFFECT_DARK_MATTER:
        {
            /*---------------------------------------------*\
            | A deep violet void that swirls slowly. Arms   |
            | of magenta and electric blue wind through it  |
            | and now and then a single spark flares white  |
            \*---------------------------------------------*/
            static const RGBColor stops[] = { ToRGBColor(0x18, 0x00, 0x48), ToRGBColor(0x48, 0x00, 0xC8),
                                              ToRGBColor(0x90, 0x00, 0xFF), ToRGBColor(0xFF, 0x00, 0xC8),
                                              ToRGBColor(0x30, 0x20, 0xFF), ToRGBColor(0x20, 0x00, 0x70) };
            double   rate  = Lerp(0.2, 1.8, s);
            double   swirl = Frac(position * 2.0 - t * 0.07 * rate + device_index * 0.29);
            double   arm   = std::pow(0.5 + 0.5 * std::cos(2.0 * PI * swirl), 3.0);
            double   mass  = Noise(position * 2.0 + t * 0.12 * rate + device_index * 4.1 + 7.0);
            RGBColor c     = Palette(stops, 6, 0.15 + 0.7 * mass + arm * 0.35);
            uint32_t h     = Hash((device_index * 6151u + led_index) * 2246822519u + 17u);
            double   phase = Frac(t * rate * (0.07 + (h & 0xFF) / 2600.0) + ((h >> 8) & 0xFFFF) / 65535.0);
            double   spark = (phase < 0.06) ? std::sin(PI * phase / 0.06) : 0.0;
            spark = spark * spark;
            return(Scale(Mix(Scale(c, 0.35 + 0.50 * arm + 0.15 * mass), ToRGBColor(0xF0, 0xD8, 0xFF), spark), bright));
        }

        case EFFECT_CANDLE:
        {
            /*---------------------------------------------*\
            | A slow sway with a quicker flutter on top,    |
            | each LED a little apart, and never below     |
            | about half, so it glows rather than blinks   |
            \*---------------------------------------------*/
            double rate  = Lerp(0.4, 2.2, s);
            double sway  = Noise(t * 0.9 * rate + device_index * 3.7);
            double flut  = Noise(t * 6.0 * rate + led_index * 0.61 + device_index * 11.0 + 50.0);
            return(Scale(base, bright * (0.55 + 0.30 * sway + 0.15 * flut)));
        }

        case EFFECT_CHASE:
        {
            /* Every third LED lit, stepping along; the step softens a little so it glides */
            double rate = Lerp(2.0, 14.0, s);
            double step = Frac((led_index + (back ? t : -t) * rate) / 3.0 + device_index * 0.34);
            double k    = (step < 1.0 / 3.0) ? 1.0 : (std::max)(0.0, 1.0 - (step - 1.0 / 3.0) * 9.0);
            return(Scale(base, bright * (0.02 + 0.98 * k)));
        }

        case EFFECT_RAIN:
        {
            /*---------------------------------------------*\
            | Three drops per device fall from the far end |
            | to the near one at their own speed, each     |
            | with a short fading tail                     |
            \*---------------------------------------------*/
            double rate = Lerp(0.25, 1.4, s);
            double k    = 0.0;
            for(unsigned int d = 0; d < 3; d++)
            {
                uint32_t h    = Hash(device_index * 92821u + d * 68917u + 5u);
                double   pace = rate * (0.7 + (h & 0xFF) / 425.0);
                double   head = 1.15 - 1.3 * Frac(t * pace + ((h >> 8) & 0xFFFF) / 65535.0);
                double   d2   = position - head;
                double   tail = (d2 >= 0.0) ? (std::max)(0.0, 1.0 - d2 / 0.16) : (std::max)(0.0, 1.0 + d2 / 0.03);
                k             = (std::max)(k, tail * tail);
            }
            return(Scale(base, bright * k));
        }

        case EFFECT_ARCTIC:
        {
            /* Ice blues drifting, with frost glints that flash near white (still bluest) */
            static const RGBColor stops[] = { ToRGBColor(0x00, 0x50, 0xFF), ToRGBColor(0x40, 0xB0, 0xFF),
                                              ToRGBColor(0x90, 0xE0, 0xFF), ToRGBColor(0x10, 0x80, 0xFF) };
            double   rate  = Lerp(0.2, 1.8, s);
            double   drift = Noise(position * 2.2 + t * 0.12 * rate + device_index * 2.9);
            RGBColor c     = Palette(stops, 4, position * 0.8 + t * 0.05 * rate + device_index * 0.2 + drift * 0.5);
            uint32_t h     = Hash((device_index * 4513u + led_index) * 2654435761u + 33u);
            double   phase = Frac(t * rate * (0.12 + (h & 0xFF) / 1500.0) + ((h >> 8) & 0xFFFF) / 65535.0);
            double   glint = (phase < 0.10) ? std::sin(PI * phase / 0.10) : 0.0;
            return(Scale(Mix(Scale(c, 0.55 + 0.45 * drift), ToRGBColor(0xD8, 0xF0, 0xFF), glint * glint), bright));
        }

        case EFFECT_FOREST:
        {
            /* Canopy greens swaying, with warm sunlight breaking through now and then */
            static const RGBColor stops[] = { ToRGBColor(0x00, 0x60, 0x10), ToRGBColor(0x10, 0xC0, 0x30),
                                              ToRGBColor(0x40, 0xFF, 0x20), ToRGBColor(0x00, 0x90, 0x50) };
            double   rate  = Lerp(0.2, 1.8, s);
            double   leaf  = Noise(position * 3.0 + t * 0.15 * rate + device_index * 3.3);
            RGBColor c     = Palette(stops, 4, position * 0.6 + t * 0.04 * rate + device_index * 0.23 + leaf * 0.6);
            double   sun   = std::pow(Noise(position * 1.4 - t * 0.20 * rate + device_index * 5.1 + 20.0), 4.0);
            return(Scale(Mix(c, ToRGBColor(0xC0, 0xFF, 0x40), sun), bright * (0.45 + 0.55 * leaf)));
        }

        case EFFECT_CANDY:
        {
            static const RGBColor stops[] = { ToRGBColor(0xFF, 0x70, 0xC0), ToRGBColor(0x70, 0xFF, 0xC8),
                                              ToRGBColor(0xB0, 0x80, 0xFF), ToRGBColor(0xFF, 0xB0, 0x70) };
            double rate = Lerp(0.15, 1.5, s);
            return(Scale(Palette(stops, 4, position * 0.7 + t * 0.05 * rate + device_index * 0.15), bright));
        }

        case EFFECT_GRADIENT:
        {
            /* To the second color, or a neighbour that leans a third of the way round the colour wheel */
            const auto near_by = [](double own, double next) { return((unsigned char)std::lround((std::min)(255.0, own * 0.45 + next * 0.75))); };
            const double   r = RGBGetRValue(base), g = RGBGetGValue(base), b = RGBGetBValue(base);
            const RGBColor neighbour = state.two_colors ? state.second : ToRGBColor(near_by(r, g), near_by(g, b), near_by(b, r));
            const double   period    = Lerp(14.0, 2.5, s);
            const double   k         = 0.5 - 0.5 * std::cos(2.0 * PI * (position - t / period + device_index * 0.12));
            return(Scale(Mix(base, neighbour, k), bright));
        }

        case EFFECT_METEOR:
        {
            /* Two streaks per device, each with its own pace and a long tail that breaks up */
            const double rate = Lerp(0.22, 1.3, s);
            double       k    = 0.0;
            for(unsigned int m = 0; m < 2; m++)
            {
                const uint32_t h    = Hash(device_index * 72689u + m * 39119u + 11u);
                const double   head = 1.9 * Frac(t * rate * (0.75 + (h & 0xFF) / 500.0) + ((h >> 8) & 0xFFFF) / 65535.0) - 0.1;
                const double   gone = head - position;
                if(gone < 0.0 || gone > 0.45)
                {
                    continue;
                }
                const double   fade = 1.0 - gone / 0.45;
                const double   dust = 0.55 + 0.45 * Noise(led_index * 1.7 + t * 9.0);
                k = (std::max)(k, fade * fade * fade * (gone < 0.06 ? 1.0 : dust));
            }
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

        bool targets_changed = (fresh.excluded     != config.excluded)
                            || (fresh.enabled      != config.enabled)
                            || (fresh.fill_in      != config.fill_in)
                            || (fresh.state.effect != config.state.effect)
                            || (fresh.state.two_colors != config.state.two_colors);

        config = fresh;

        if(targets_changed)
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
            if(!(controller->GetFlags() & CONTROLLER_FLAG_LOCAL) || !Drives(controller, config))
            {
                continue;
            }

            sorted.push_back({ TrapShackLighting::ControllerKey(controller), controller });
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

        LOG_INFO("[TrapShack Sync] Drawing %s on %u device(s)", TrapShackLighting::Effect(config.state.effect).name.c_str(), (unsigned int)targets.size());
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
