/*---------------------------------------------------------*\
| RGBController_WLED.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include "RGBController_WLED.h"

using json = nlohmann::json;

/**------------------------------------------------------------------*\
    @name WLED
    @category LEDStrip
    @type Network
    @save :x:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectWLEDControllers
    @comment Found automatically on the local network (mDNS). Effects
        use WLED's built-in effects; Direct streams over DDP.
\*-------------------------------------------------------------------*/

namespace
{
    enum
    {
        WLED_MODE_DIRECT    = -1,
        WLED_MODE_OFF       = -2,
    };

    struct ModeSpec
    {
        const char*                 name;
        std::vector<std::string>    wled_names;
        bool                        uses_color;
        bool                        uses_speed;
    };
}

RGBController_WLED::RGBController_WLED(const WLEDInfo& wled_info)
{
    info        = wled_info;

    name        = info.name.empty() ? std::string("WLED") : info.name;
    vendor      = "WLED";
    type        = DEVICE_TYPE_LEDSTRIP;
    description = "WLED at " + info.ip;
    version     = info.version;
    serial      = info.mac;
    location    = "WLED: " + (info.mac.empty() ? info.ip : info.mac);

    /*-----------------------------------------------------*\
    | Direct: per-LED over DDP                              |
    \*-----------------------------------------------------*/
    mode direct;
    direct.name         = "Direct";
    direct.value        = 0;
    direct.flags        = MODE_FLAG_HAS_PER_LED_COLOR;
    direct.color_mode   = MODE_COLORS_PER_LED;
    modes.push_back(direct);
    effect_ids.push_back(WLED_MODE_DIRECT);

    /*-----------------------------------------------------*\
    | WLED's own effects, matched by name so any WLED       |
    | version works                                         |
    \*-----------------------------------------------------*/
    const ModeSpec specs[] =
    {
        { "Static",         { "Solid" },                                true,  false },
        { "Breathing",      { "Breathe" },                              true,  true  },
        { "Flashing",       { "Blink", "Strobe" },                      true,  true  },
        { "Spectrum Cycle", { "Colorloop", "Color Loop" },              false, true  },
        { "Rainbow Wave",   { "Rainbow" },                              false, true  },
        { "Comet",          { "Comet", "Lighthouse", "Scanner" },       true,  true  },
        { "Starlight",      { "Twinkle", "Sparkle", "Twinklefox" },     true,  true  },
    };

    for(const ModeSpec& spec : specs)
    {
        int effect = WLED::FindEffect(info, spec.wled_names);
        if(effect < 0)
        {
            continue;
        }

        mode m;
        m.name           = spec.name;
        m.value          = (int)modes.size();
        m.flags          = MODE_FLAG_HAS_BRIGHTNESS;
        m.brightness_min = 0;
        m.brightness_max = 100;
        m.brightness     = 100;
        m.color_mode     = MODE_COLORS_NONE;

        if(spec.uses_color)
        {
            m.flags     |= MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
            m.color_mode = MODE_COLORS_MODE_SPECIFIC;
            m.colors_min = 1;
            m.colors_max = 1;
            m.colors.resize(1, ToRGBColor(255, 0, 0));
        }

        if(spec.uses_speed)
        {
            m.flags     |= MODE_FLAG_HAS_SPEED;
            m.speed_min  = 0;
            m.speed_max  = 100;
            m.speed      = 50;
        }

        modes.push_back(m);
        effect_ids.push_back(effect);
    }

    mode off;
    off.name        = "Off";
    off.value       = (int)modes.size();
    off.flags       = 0;
    off.color_mode  = MODE_COLORS_NONE;
    modes.push_back(off);
    effect_ids.push_back(WLED_MODE_OFF);

    /*-----------------------------------------------------*\
    | DDP sender for Direct; its keep-alive only runs while |
    | Direct is active                                      |
    \*-----------------------------------------------------*/
    DDPDevice dev;
    dev.name     = name;
    dev.ip       = info.ip;
    dev.port     = DDP_DEFAULT_PORT;
    dev.num_leds = info.led_count;

    ddp = new DDPController(std::vector<DDPDevice>{ dev });
    ddp->SetKeepaliveTime(0);

    active_mode = 1 < (int)modes.size() ? 1 : 0;

    SetupZones();
}

RGBController_WLED::~RGBController_WLED()
{
    Shutdown();
    delete ddp;
}

void RGBController_WLED::SetupZones()
{
    zones.clear();
    leds.clear();

    zone z;
    z.name       = "Strip";
    z.type       = ZONE_TYPE_LINEAR;
    z.leds_min   = info.led_count;
    z.leds_max   = info.led_count;
    z.leds_count = info.led_count;
    zones.push_back(z);

    for(unsigned int i = 0; i < info.led_count; i++)
    {
        led l;
        l.name  = "LED " + std::to_string(i + 1);
        l.value = i;
        leds.push_back(l);
    }

    SetupColors();
}

void RGBController_WLED::DeviceUpdateLEDs()
{
    if(active_mode < 0 || active_mode >= (int)effect_ids.size() || effect_ids[active_mode] != WLED_MODE_DIRECT)
    {
        return;
    }

    if(!streaming)
    {
        /*-------------------------------------------------*\
        | Keep WLED in live mode while Direct is active     |
        \*-------------------------------------------------*/
        ddp->SetKeepaliveTime(1000);
        streaming = true;
    }

    std::vector<unsigned int> frame(colors.begin(), colors.end());
    ddp->UpdateLEDs(frame);
}

void RGBController_WLED::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateLEDs();
}

void RGBController_WLED::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateLEDs();
}

void RGBController_WLED::DeviceUpdateMode()
{
    if(active_mode < 0 || active_mode >= (int)effect_ids.size())
    {
        return;
    }

    int effect = effect_ids[active_mode];

    if(effect == WLED_MODE_DIRECT)
    {
        DeviceUpdateLEDs();
        return;
    }

    /*-----------------------------------------------------*\
    | Leaving Direct: stop streaming and tell WLED to drop  |
    | live mode straight away                               |
    \*-----------------------------------------------------*/
    if(streaming)
    {
        ddp->SetKeepaliveTime(0);
        streaming = false;
    }

    json state;
    state["live"] = false;

    if(effect == WLED_MODE_OFF)
    {
        state["on"] = false;
        WLED::PostState(info.ip, state);
        return;
    }

    const mode& m = modes[active_mode];

    unsigned int brightness = (m.flags & MODE_FLAG_HAS_BRIGHTNESS) ? m.brightness : 100;
    state["on"]  = brightness > 0;
    state["bri"] = (std::max)(1u, brightness * 255u / 100u);

    json segments = json::array();
    for(int id : info.segments)
    {
        json seg;
        seg["id"] = id;
        seg["fx"] = effect;

        if(m.flags & MODE_FLAG_HAS_SPEED)
        {
            seg["sx"] = m.speed * 255u / 100u;
        }

        if(!m.colors.empty())
        {
            RGBColor c = m.colors[0];
            seg["col"] = json::array({ json::array({ RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c) }) });
        }

        segments.push_back(seg);
    }
    state["seg"] = segments;

    WLED::PostState(info.ip, state);
}
