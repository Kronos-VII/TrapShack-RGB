/*---------------------------------------------------------*\
| RGBController_LianLiWireless.cpp                          |
|                                                           |
|   RGBController for Lian Li wireless fans and Strimers    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_LianLiWireless.h"
#include "LogManager.h"

using namespace LianLiWireless;

/**------------------------------------------------------------------*\
    @name Lian Li Wireless (SL / TL / SL-INF / CL Wireless, Strimer Wireless)
    @category Cooler
    @type USB
    @save :white_check_mark:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectLianLiWirelessControllers
    @comment Needs both the TX and RX dongles. Devices must be bound
        to the TX dongle once (L-Connect 3 binding is reused). Effects
        are uploaded to the devices and play on their own, and are
        remembered by the devices.
\*-------------------------------------------------------------------*/

namespace
{
    mode MakeMode(const char* name, EffectMode value, unsigned int flags, unsigned int color_mode)
    {
        mode m;
        m.name       = name;
        m.value      = value;
        m.flags      = flags;
        m.color_mode = color_mode;

        if(flags & MODE_FLAG_HAS_SPEED)
        {
            m.speed_min = 0;
            m.speed_max = 100;
            m.speed     = 50;
        }

        if(flags & MODE_FLAG_HAS_BRIGHTNESS)
        {
            m.brightness_min = 0;
            m.brightness_max = 100;
            m.brightness     = 100;
        }

        if(flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR)
        {
            m.colors_min = 1;
            m.colors_max = (value == EFFECT_STATIC) ? 1 : 2;
            m.colors.resize(1, ToRGBColor(255, 0, 0));
        }

        return(m);
    }

    Color FromRGBColor(RGBColor c)
    {
        return(Color{ (uint8_t)RGBGetRValue(c), (uint8_t)RGBGetGValue(c), (uint8_t)RGBGetBValue(c) });
    }
}

RGBController_LianLiWireless::RGBController_LianLiWireless(std::shared_ptr<Dongle> dongle_ptr, const DeviceInfo& info)
{
    dongle      = dongle_ptr;
    device      = info;

    name        = info.name;
    vendor      = "Lian Li";
    type        = (info.family == FAMILY_STRIMER) ? DEVICE_TYPE_LEDSTRIP : DEVICE_TYPE_COOLER;
    description = "Lian Li wireless device";
    location    = "Lian Li Wireless: " + MacToString(info.mac);
    serial      = MacToString(info.mac);
    version     = "";

    const unsigned int color_flags = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_AUTOMATIC_SAVE;
    const unsigned int anim_flags  = color_flags | MODE_FLAG_HAS_SPEED;
    const unsigned int rgb_flags   = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_AUTOMATIC_SAVE;

    /*-----------------------------------------------------*\
    | Uploads are tiny and fast, so Direct is fine for live |
    | colour picking.                                       |
    \*-----------------------------------------------------*/
    modes.push_back(MakeMode("Direct",         EFFECT_DIRECT,    MODE_FLAG_HAS_PER_LED_COLOR,                          MODE_COLORS_PER_LED));
    modes.push_back(MakeMode("Static",         EFFECT_STATIC,    color_flags,                                          MODE_COLORS_MODE_SPECIFIC));
    modes.push_back(MakeMode("Breathing",      EFFECT_BREATHING, anim_flags,                                           MODE_COLORS_MODE_SPECIFIC));
    modes.push_back(MakeMode("Flashing",       EFFECT_FLASHING,  anim_flags,                                           MODE_COLORS_MODE_SPECIFIC));
    modes.push_back(MakeMode("Spectrum Cycle", EFFECT_SPECTRUM,  rgb_flags,                                            MODE_COLORS_NONE));
    modes.push_back(MakeMode("Rainbow Wave",   EFFECT_RAINBOW,   rgb_flags,                                            MODE_COLORS_NONE));
    modes.push_back(MakeMode("Comet",          EFFECT_COMET,     anim_flags,                                           MODE_COLORS_MODE_SPECIFIC));
    modes.push_back(MakeMode("Starlight",      EFFECT_STARLIGHT, anim_flags,                                           MODE_COLORS_MODE_SPECIFIC));
    /*-----------------------------------------------------*\
    | The app's scenes (Aurora, Galaxy...), drawn by the    |
    | app and uploaded as a loop                           |
    \*-----------------------------------------------------*/
    if(GetSceneRenderer())
    {
        for(const std::string& scene : SceneNames())
        {
            modes.push_back(MakeMode(scene.c_str(), EFFECT_SCENE, rgb_flags, MODE_COLORS_NONE));
        }
    }

    modes.push_back(MakeMode("Off",            EFFECT_OFF,       MODE_FLAG_AUTOMATIC_SAVE,                             MODE_COLORS_NONE));

    active_mode = 0;

    SetupZones();
}

RGBController_LianLiWireless::~RGBController_LianLiWireless()
{
    Shutdown();
}

void RGBController_LianLiWireless::SetupZones()
{
    zones.clear();
    leds.clear();

    auto add_zone = [this](const std::string& zone_name, unsigned int count, zone_type ztype)
    {
        zone z;
        z.name       = zone_name;
        z.type       = ztype;
        z.leds_min   = count;
        z.leds_max   = count;
        z.leds_count = count;
        zones.push_back(z);

        for(unsigned int i = 0; i < count; i++)
        {
            led l;
            l.name  = zone_name + " LED " + std::to_string(i + 1);
            l.value = (unsigned int)leds.size();
            leds.push_back(l);
        }
    };

    if(device.family == FAMILY_STRIMER)
    {
        add_zone("Strimer", device.total_leds, ZONE_TYPE_LINEAR);
    }
    else if(device.family == FAMILY_CASE)
    {
        add_zone("Lighting", device.total_leds, ZONE_TYPE_LINEAR);
    }
    else
    {
        if(device.pump_leds > 0)
        {
            add_zone("Pump", device.pump_leds, ZONE_TYPE_LINEAR_LOOP);
        }

        for(unsigned int fan = 0; fan < device.fan_count; fan++)
        {
            add_zone("Fan " + std::to_string(fan + 1), device.leds_per_fan, ZONE_TYPE_LINEAR_LOOP);
        }
    }

    SetupColors();
}

void RGBController_LianLiWireless::Upload()
{
    if(active_mode < 0 || active_mode >= (int)modes.size())
    {
        return;
    }

    const mode& m = modes[active_mode];

    EffectParams params;
    params.mode       = (EffectMode)m.value;
    params.speed      = m.speed;
    params.brightness = (m.flags & MODE_FLAG_HAS_BRIGHTNESS) ? m.brightness : 100;

    if(!m.colors.empty())
    {
        params.color = FromRGBColor(m.colors[0]);
    }

    if((m.colors.size() > 1) && (m.colors[1] != m.colors[0]))
    {
        params.two_colors = true;
        params.second     = FromRGBColor(m.colors[1]);
    }

    if(params.mode == EFFECT_SCENE)
    {
        params.scene = m.name;
    }

    if(params.mode == EFFECT_DIRECT)
    {
        params.per_led.reserve(colors.size());
        for(RGBColor c : colors)
        {
            params.per_led.push_back(FromRGBColor(c));
        }
    }

    std::shared_ptr<RgbUpload> upload = std::make_shared<RgbUpload>();

    if(!BuildEffectUpload(params, device, *upload))
    {
        LOG_WARNING("[Lian Li Wireless] Could not build effect %s for %s", m.name.c_str(), name.c_str());
        return;
    }

    dongle->SetTarget(device.mac, upload);
}

void RGBController_LianLiWireless::DeviceUpdateLEDs()
{
    Upload();
}

void RGBController_LianLiWireless::DeviceUpdateZoneLEDs(int /*zone*/)
{
    Upload();
}

void RGBController_LianLiWireless::DeviceUpdateSingleLED(int /*led*/)
{
    Upload();
}

void RGBController_LianLiWireless::DeviceUpdateMode()
{
    Upload();
}
