/*---------------------------------------------------------*\
| TrapShackArtCompose.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackArtCompose.h"

#include <algorithm>
#include <cmath>

namespace TrapShackArtCompose
{
    namespace
    {
        /* Linear light to sRGB bytes, through a table fine enough for dark greys */
        const int STEPS = 4096;

        const std::vector<uint8_t>& SrgbTable()
        {
            static const std::vector<uint8_t> table = []()
            {
                std::vector<uint8_t> t(STEPS + 1);
                for(int i = 0; i <= STEPS; i++)
                {
                    double l = (double)i / STEPS;
                    double s = l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1.0 / 2.4) - 0.055;
                    t[(size_t)i] = (uint8_t)std::clamp((int)std::lround(s * 255.0), 0, 255);
                }
                return(t);
            }();
            return(table);
        }

        inline uint32_t Byte(const std::vector<uint8_t>& table, float l)
        {
            int i = (int)(std::clamp(l, 0.0f, 1.0f) * STEPS + 0.5f);
            return(table[(size_t)i]);
        }

        /*-------------------------------------------------*\
        | A light seen straight on: its colour, and as it   |
        | gets brighter a little white, the way an LED      |
        | behind frosted plastic looks                      |
        \*-------------------------------------------------*/
        const float DIRECT_GAIN = 1.10f;
        const float WHITE_LIFT  = 0.004f;

        inline Rgb Glowing(const Rgb& c)
        {
            float v = std::max({ c.r, c.g, c.b });
            float w = WHITE_LIFT * v;
            return(Rgb{ (c.r + w) * DIRECT_GAIN, (c.g + w) * DIRECT_GAIN, (c.b + w) * DIRECT_GAIN });
        }

        /* Black metal under cool studio light */
        const Rgb METAL = { 1.12f, 1.17f, 1.36f };

        /* How strongly the lights colour what they shine on */
        const float SPILL = 1.75f;

        /*-------------------------------------------------*\
        | Very bright light levels off without changing its |
        | colour: red stays red instead of turning pink     |
        \*-------------------------------------------------*/
        const float KNEE = 0.60f;

        inline float Level(float most)
        {
            return(most <= KNEE ? 1.0f : (KNEE + (1.0f - KNEE) * (1.0f - std::exp((KNEE - most) / (1.0f - KNEE)))) / most);
        }
    }

    int ZoneOf(int light, double along)
    {
        return(std::clamp(light, 0, LIGHTS - 1) * 4 + std::clamp((int)(along * 4.0), 0, 3));
    }

    Layers Scale(const Layers& in, int width, int height)
    {
        Layers out;
        out.width  = std::max(1, width);
        out.height = std::max(1, height);
        const size_t count = (size_t)out.width * (size_t)out.height;
        out.base.assign(count, 0.0f);
        out.cover.assign(count, 0.0f);
        for(int z = 0; z < ZONES; z++) out.glow[z].assign(count, 0.0f);
        for(int k = 0; k < 2; k++) out.direct[k].assign(count, Direct{});

        const double sx = (double)in.width / out.width, sy = (double)in.height / out.height;

        struct Seen { int key; float w; };
        std::vector<Seen> seen;

        for(int y = 0; y < out.height; y++)
        {
            const double y0 = y * sy, y1 = (y + 1) * sy;
            for(int x = 0; x < out.width; x++)
            {
                const double x0 = x * sx, x1 = (x + 1) * sx;
                const size_t o = (size_t)y * out.width + x;
                double area = 0.0, total = 0.0, base = 0.0, glow[ZONES] = {};
                seen.clear();

                /* Every source pixel the new one covers, by how much of it */
                for(int j = (int)y0; j < std::min(in.height, (int)std::ceil(y1)); j++)
                {
                    const double wy = std::min(y1, j + 1.0) - std::max(y0, (double)j);
                    for(int i = (int)x0; i < std::min(in.width, (int)std::ceil(x1)); i++)
                    {
                        const size_t s = (size_t)j * in.width + i;
                        const double part = wy * (std::min(x1, i + 1.0) - std::max(x0, (double)i));
                        const double w = part * in.cover[s];
                        area += part;
                        if(w <= 0.0) continue;
                        total += w;
                        base  += w * in.base[s];
                        for(int z = 0; z < ZONES; z++) glow[z] += w * in.glow[z][s];
                        for(int k = 0; k < 2; k++)
                        {
                            const Direct& d = in.direct[k][s];
                            if(d.seen <= 0.0f) continue;
                            const int key = d.dev * PLACES + d.place % PLACES;
                            auto it = std::find_if(seen.begin(), seen.end(), [key](const Seen& e) { return(e.key == key); });
                            if(it == seen.end()) seen.push_back({ key, (float)(w * d.seen) });
                            else it->w += (float)(w * d.seen);
                        }
                    }
                }
                if(total <= 0.0) continue;

                out.base[o]  = (float)(base / total);
                out.cover[o] = (float)(total / area);
                for(int z = 0; z < ZONES; z++) out.glow[z][o] = (float)(glow[z] / total);
                std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return(a.w > b.w); });
                for(int k = 0; k < 2 && k < (int)seen.size(); k++)
                {
                    out.direct[k][o] = Direct{ (uint8_t)(seen[(size_t)k].key / PLACES), (uint8_t)(seen[(size_t)k].key % PLACES), (float)(seen[(size_t)k].w / total) };
                }
            }
        }
        return(out);
    }

    void Compose(const Layers& layers, const Rgb zones[ZONES], const Rgb lights[LIGHTS][PLACES], uint32_t* pixels)
    {
        const std::vector<uint8_t>& table = SrgbTable();
        const size_t count = (size_t)layers.width * (size_t)layers.height;

        /* Zones that are dark cost nothing */
        int lit[ZONES], n = 0;
        for(int z = 0; z < ZONES; z++) if(zones[z].r > 0.0f || zones[z].g > 0.0f || zones[z].b > 0.0f) lit[n++] = z;

        for(size_t i = 0; i < count; i++)
        {
            const float cover = layers.cover[i];
            if(cover <= 0.0f) { pixels[i] = 0; continue; }
            float b = layers.base[i];
            float r = b * METAL.r, g = b * METAL.g, bl = b * METAL.b;
            for(int k = 0; k < n; k++)
            {
                const int   z = lit[k];
                const float v = layers.glow[z][i] * SPILL;
                r  += zones[z].r * v;
                g  += zones[z].g * v;
                bl += zones[z].b * v;
            }
            for(int k = 0; k < 2; k++)
            {
                const Direct& d = layers.direct[k][i];
                if(d.seen <= 0.0f) continue;
                Rgb c = Glowing(lights[d.dev % LIGHTS][d.place % PLACES]);
                r  += c.r * d.seen;
                g  += c.g * d.seen;
                bl += c.b * d.seen;
            }
            const float level = Level(std::max({ r, g, bl }));
            const uint32_t a = (uint32_t)(std::min(1.0f, cover) * 255.0f + 0.5f);
            const auto     part = [a](uint32_t v) { return((v * a + 127) / 255); };
            pixels[i] = (a << 24) | (part(Byte(table, r * level)) << 16) | (part(Byte(table, g * level)) << 8) | part(Byte(table, bl * level));
        }
    }
}
