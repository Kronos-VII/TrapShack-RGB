/*---------------------------------------------------------*\
| TrapShackHeat.h                                           |
|                                                           |
|   What is a good, a warm and a hot temperature, and the   |
|   colour it is shown in: green, amber, red and smoothly   |
|   between them. The app, the cooler's screen and the      |
|   displays all ask here, so they always agree. Only for   |
|   the eye: the fan engine has safety limits of its own.   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <cmath>
#include <string>

namespace TrapShackHeat
{
    struct Colour
    {
        int r, g, b;
    };

    /* The status colours of the app */
    constexpr Colour GOOD { 0x16, 0xD0, 0x2E };
    constexpr Colour MILD { 0xB4, 0xD0, 0x32 };     /* halfway to warm: mixed from the two it would be a dull olive */
    constexpr Colour WARM { 0xE6, 0xAC, 0x42 };
    constexpr Colour HOT  { 0xFF, 0x45, 0x45 };
    constexpr Colour PLAIN { 0xF5, 0xF5, 0xF5 };    /* the text of the app */

    /* In degrees Celsius: green up to good, amber at warm, red from hot */
    struct Scale
    {
        double good, warm, hot;
    };

    /* None for what is no temperature */
    inline const Scale* Of(const std::string& kind)
    {
        static constexpr Scale CPU    { 60, 75, 85 };
        static constexpr Scale GPU    { 60, 73, 83 };
        static constexpr Scale LIQUID { 34, 40, 45 };
        static constexpr Scale VRM    { 75, 90, 100 };     /* made to run warmer than the rest */
        static constexpr Scale SPOT   { 75, 90, 100 };     /* a graphics card's hottest point    */
        static constexpr Scale VRAM   { 80, 94, 104 };
        static constexpr Scale DRIVE  { 55, 68, 78 };
        static constexpr Scale BOARD  { 55, 70, 85 };

        return(kind == "cpu" ? &CPU : kind == "gpu" ? &GPU : kind == "liquid" ? &LIQUID : kind == "vrm" ? &VRM
             : kind == "hotspot" ? &SPOT : kind == "vram" ? &VRAM : kind == "drive" ? &DRIVE : kind == "board" ? &BOARD : nullptr);
    }

    inline Colour Mix(Colour a, Colour b, double part)
    {
        const auto between = [part](int from, int to) { return((int)std::lround(from + (to - from) * part)); };
        return(Colour { between(a.r, b.r), between(a.g, b.g), between(a.b, b.b) });
    }

    inline Colour Paint(const Scale& scale, double celsius)
    {
        if(celsius <= scale.good) return(GOOD);
        if(celsius >= scale.hot)  return(HOT);
        if(celsius >= scale.warm) return(Mix(WARM, HOT, (celsius - scale.warm) / (scale.hot - scale.warm)));

        const double way = 2.0 * (celsius - scale.good) / (scale.warm - scale.good);
        return(way < 1.0 ? Mix(GOOD, MILD, way) : Mix(MILD, WARM, way - 1.0));
    }

    /* In the app's own windows: only what is getting warm stands out. A cooler's or display's screen uses Paint */
    inline Colour Calm(const Scale& scale, double celsius)
    {
        if(celsius <= scale.good) return(PLAIN);
        if(celsius >= scale.warm) return(Paint(scale, celsius));
        return(Mix(PLAIN, WARM, (celsius - scale.good) / (scale.warm - scale.good)));
    }

    inline const char* Word(const Scale& scale, double celsius)
    {
        return(celsius >= scale.hot ? "Hot" : celsius >= scale.warm ? "Warm" : "Good");
    }
}
