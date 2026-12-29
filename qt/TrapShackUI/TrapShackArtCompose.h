/*---------------------------------------------------------*\
| TrapShackArtCompose.h                                      |
|                                                           |
|   Hardware pictures are rendered once, offline            |
|   (artrender/), into layers: the part with its lights     |
|   off, the light each zone throws for a white light, and  |
|   which light each pixel shows straight on. Light adds    |
|   up, so the part in any colours is the base plus each    |
|   zone's layer in its colour, plus the lights themselves. |
|   No Qt here, so it is tested on its own.                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <cstdint>
#include <vector>

namespace TrapShackArtCompose
{
    const int LIGHTS  = 3;              /* the most lights one part has              */
    const int PLACES  = 32;             /* places along each light                   */
    const int ZONES   = LIGHTS * 4;     /* a quarter of one light throws one layer   */

    struct Rgb
    {
        float r = 0.0f, g = 0.0f, b = 0.0f;
    };

    /* A light seen in a pixel: which, where along it, and how much of the pixel it fills */
    struct Direct
    {
        uint8_t dev   = 0;
        uint8_t place = 0;
        float   seen  = 0.0f;
    };

    struct Layers
    {
        int                 width  = 0;
        int                 height = 0;
        std::vector<float>  base;               /* linear light, width x height           */
        std::vector<float>  cover;              /* how much of each pixel the part fills  */
        std::vector<float>  glow[ZONES];        /* linear light from a white zone; empty where it throws none */
        std::vector<Direct> direct[2];          /* up to two lights seen in each pixel     */
    };

    /* The zone a place (0..1) along a light belongs to */
    int  ZoneOf(int light, double along);

    /* The layers at another size: light averaged over the area each new
       pixel covers, and the two lights seen most in it */
    Layers Scale(const Layers& layers, int width, int height);

    /* Adds the layers up: zones[z] is each zone's colour, lights[light][place]
       each light's own colour (linear, 0..1). Writes premultiplied 0xAARRGGBB pixels */
    void Compose(const Layers& layers, const Rgb zones[ZONES], const Rgb lights[LIGHTS][PLACES], uint32_t* pixels);
}
