/*---------------------------------------------------------*\
| TrapShackSync.h                                           |
|                                                           |
|   Optional "Sync effects across all devices" engine.      |
|                                                           |
|   Hardware effects run on each device's own clock, so a   |
|   rainbow on the motherboard, RAM and keyboard drift      |
|   apart. When sync is on and an animated effect is        |
|   chosen, this engine draws the effect itself and streams |
|   it to every device that supports direct (per-LED)       |
|   control, so they all move together. Devices without     |
|   direct control keep their hardware effect.              |
|                                                           |
|   It runs where the devices live (the background service, |
|   or the app when there is no service), so it keeps going |
|   with the app closed. It sleeps completely when sync is  |
|   off or the effect is not animated.                      |
|                                                           |
|   No Qt here: this also runs in the headless service.     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>
#include "nlohmann/json.hpp"
#include "TrapShackLighting.h"

namespace TrapShackSync
{
    static const char* const SETTINGS_KEY = "TrapShackSync";

    /*-----------------------------------------------------*\
    | Frame rates: smooth enough for these effects while    |
    | keeping bus traffic low. SMBus devices (motherboard   |
    | and RAM) are slower to write, so they get half.       |
    \*-----------------------------------------------------*/
    static const unsigned int FRAME_MS          = 50;   /* 20 fps */
    static const unsigned int SLOW_BUS_DIVIDER  = 2;    /* 10 fps */

    struct Config
    {
        bool                        enabled     = false;    /* keep every device in step    */
        bool                        fill_in     = true;     /* draw effects a device lacks  */
        TrapShackLightingState      state;
        std::vector<std::string>    excluded;
    };

    Config          ConfigFromJson(const nlohmann::json& j);
    nlohmann::json  ConfigToJson(const Config& config);

    /*-----------------------------------------------------*\
    | Effects that move (static and off need no syncing)    |
    \*-----------------------------------------------------*/
    bool            IsAnimated(int effect);

    /*-----------------------------------------------------*\
    | Whether the engine draws a device itself. Same answer |
    | for a device in the app and its twin in the service.  |
    \*-----------------------------------------------------*/
    bool            Handles(RGBController* controller);
    int             DirectMode(RGBController* controller);

    bool            IsActive(const Config& config);

    /*-----------------------------------------------------*\
    | Whether a device has the effect built in              |
    \*-----------------------------------------------------*/
    bool            IsNative(RGBController* controller, int effect);

    /*-----------------------------------------------------*\
    | Whether the engine draws this device for a config:    |
    | always when syncing, otherwise only for effects the   |
    | device can't do itself. Scenes are always drawn.      |
    \*-----------------------------------------------------*/
    bool            Drives(RGBController* controller, const Config& config);

    /*-----------------------------------------------------*\
    | Start the engine in the process that owns devices     |
    \*-----------------------------------------------------*/
    void            Start();

    /*-----------------------------------------------------*\
    | Pure frame maths, exposed for tests                   |
    \*-----------------------------------------------------*/
    RGBColor        LedColor(const TrapShackLightingState& state, double seconds, unsigned int device_index, unsigned int led_index, float position);
}
