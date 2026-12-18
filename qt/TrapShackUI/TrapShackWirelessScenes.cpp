/*---------------------------------------------------------*\
| TrapShackWirelessScenes.cpp                               |
|                                                           |
|   Lian Li wireless fans play uploaded loops rather than a |
|   live stream. This hands them the app's own scene        |
|   renderer, so Aurora, Galaxy, Dark Matter and the rest   |
|   look the same on the fans as they do in the app.        |
|                                                           |
|   This file is part of TrapShack RGB.                     |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackSync.h"
#include "TrapShackLighting.h"
#include "LianLiWirelessEffects.h"

namespace
{
    const int scenes[] = { EFFECT_AURORA, EFFECT_FIRE, EFFECT_OCEAN, EFFECT_NEON, EFFECT_SUNSET, EFFECT_GALAXY, EFFECT_DARK_MATTER,
                           EFFECT_ARCTIC, EFFECT_FOREST, EFFECT_CANDY };

    /*-----------------------------------------------------*\
    | Mode names carry a prefix so they never collide with  |
    | a hardware effect of the same name on other devices   |
    \*-----------------------------------------------------*/
    std::string ModeName(int effect)
    {
        return("TrapShack " + TrapShackLighting::Effect(effect).name);
    }

    bool Register()
    {
        std::vector<std::string> names;
        for(int effect : scenes)
        {
            names.push_back(ModeName(effect));
        }

        LianLiWireless::SetSceneRenderer([](const std::string& scene, unsigned int speed, double seconds, unsigned int group, unsigned int led, float position)
        {
            TrapShackLightingState state;
            state.effect     = EFFECT_AURORA;
            state.brightness = 100;
            state.speed      = (int)speed;

            for(int effect : scenes)
            {
                if(ModeName(effect) == scene)
                {
                    state.effect = effect;
                    state.color  = TrapShackLighting::Effect(effect).scene_color;
                    break;
                }
            }

            RGBColor c = TrapShackSync::LedColor(state, seconds, group, led, position);
            return(LianLiWireless::Color{ (uint8_t)RGBGetRValue(c), (uint8_t)RGBGetGValue(c), (uint8_t)RGBGetBValue(c) });
        }, names);

        return(true);
    }

    const bool registered = Register();
}
