/*---------------------------------------------------------*\
| TrapShackPcCompose.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPcCompose.h"

#include <algorithm>
#include <cmath>

namespace TrapShackPcCompose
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
        const float DIRECT_GAIN = 1.25f;
        const float WHITE_LIFT  = 0.08f;

        inline Rgb Glowing(const Rgb& c)
        {
            float v = std::max({ c.r, c.g, c.b });
            float w = WHITE_LIFT * v;
            return(Rgb{ (c.r + w) * DIRECT_GAIN, (c.g + w) * DIRECT_GAIN, (c.b + w) * DIRECT_GAIN });
        }
    }

    int ZoneOf(int dev)
    {
        if(dev >= 10 && dev <= 12) return(0);
        if(dev >= 20 && dev <= 22) return(1);
        if(dev >= 30 && dev <= 32) return(2);
        if(dev == 40)              return(3);
        if(dev == 2)               return(4);
        if(dev == 50 || dev == 51) return(5);
        if(dev == 4)               return(6);
        return(7);
    }

    Layers Scale(const Layers& in, int width, int height)
    {
        Layers out;
        out.width  = std::max(1, width);
        out.height = std::max(1, height);
        const size_t count = (size_t)out.width * (size_t)out.height;
        out.base.assign(count, 0.0f);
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
                double total = 0.0, base = 0.0, glow[ZONES] = {};
                seen.clear();

                /* Every source pixel the new one covers, by how much of it */
                for(int j = (int)y0; j < std::min(in.height, (int)std::ceil(y1)); j++)
                {
                    const double wy = std::min(y1, j + 1.0) - std::max(y0, (double)j);
                    for(int i = (int)x0; i < std::min(in.width, (int)std::ceil(x1)); i++)
                    {
                        const double w = wy * (std::min(x1, i + 1.0) - std::max(x0, (double)i));
                        if(w <= 0.0) continue;
                        const size_t s = (size_t)j * in.width + i;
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

                out.base[o] = (float)(base / total);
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

    void Compose(const Layers& layers, const Rgb zones[ZONES], const Rgb lights[DEVICES][PLACES], uint32_t* pixels)
    {
        const std::vector<uint8_t>& table = SrgbTable();
        const size_t count = (size_t)layers.width * (size_t)layers.height;

        /* Zones that are dark cost nothing */
        int lit[ZONES], n = 0;
        for(int z = 0; z < ZONES; z++) if(zones[z].r > 0.0f || zones[z].g > 0.0f || zones[z].b > 0.0f) lit[n++] = z;

        for(size_t i = 0; i < count; i++)
        {
            float b = layers.base[i];
            float r = b, g = b, bl = b;
            for(int k = 0; k < n; k++)
            {
                const int   z = lit[k];
                const float v = layers.glow[z][i];
                r  += zones[z].r * v;
                g  += zones[z].g * v;
                bl += zones[z].b * v;
            }
            for(int k = 0; k < 2; k++)
            {
                const Direct& d = layers.direct[k][i];
                if(d.seen <= 0.0f) continue;
                Rgb c = Glowing(lights[d.dev % DEVICES][d.place % PLACES]);
                r  += c.r * d.seen;
                g  += c.g * d.seen;
                bl += c.b * d.seen;
            }
            pixels[i] = 0xFF000000u | (Byte(table, r) << 16) | (Byte(table, g) << 8) | Byte(table, bl);
        }
    }
}
