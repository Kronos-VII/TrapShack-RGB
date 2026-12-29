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

        /* Black metal under studio light */
        const Rgb METAL = { 1.17f, 1.17f, 1.20f };

        /* How strongly the lights colour what they shine on */
        const float SPILL = 1.75f;

        /*-------------------------------------------------*\
        | Very bright light levels off without changing its |
        | colour: red stays red instead of turning pink     |
        \*-------------------------------------------------*/
        const float KNEE = 0.60f;

        /* The light four zones throw on a row, in one of the three colours */
        void Add(float* to, const float* const glow[4], size_t from, size_t count, float c0, float c1, float c2, float c3)
        {
            const float* g0 = glow[0] + from;
            const float* g1 = glow[1] + from;
            const float* g2 = glow[2] + from;
            const float* g3 = glow[3] + from;
            for(size_t x = 0; x < count; x++)
            {
                to[x] = to[x] + c0 * g0[x] + c1 * g1[x] + c2 * g2[x] + c3 * g3[x];
            }
        }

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
        int thrown[ZONES], zones = 0;
        for(int z = 0; z < ZONES; z++)
        {
            if(in.glow[z].empty()) continue;
            out.glow[z].assign(count, 0.0f);
            thrown[zones++] = z;
        }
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
                        for(int k = 0; k < zones; k++) glow[k] += w * in.glow[thrown[k]][s];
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
                for(int k = 0; k < zones; k++) out.glow[thrown[k]][o] = (float)(glow[k] / total);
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
        const uint8_t* const        table = SrgbTable().data();
        const size_t                width = (size_t)layers.width;

        /* Zones that are dark or throw no light cost nothing */
        int lit[ZONES], n = 0;
        for(int z = 0; z < ZONES; z++) if(!layers.glow[z].empty() && (zones[z].r > 0.0f || zones[z].g > 0.0f || zones[z].b > 0.0f)) lit[n++] = z;

        Rgb glowing[LIGHTS][PLACES];
        for(int light = 0; light < LIGHTS; light++) for(int p = 0; p < PLACES; p++) glowing[light][p] = Glowing(lights[light][p]);

        /* A row at a time, one simple step over the whole row after another: several pixels go at once */
        std::vector<float> row(width * 3);
        std::vector<int>   step(width * 3);
        float* const       r = row.data();
        float* const       g = r + width;
        float* const       b = g + width;

        for(int y = 0; y < layers.height; y++, pixels += width)
        {
            const size_t start = (size_t)y * width;
            const float* cover = layers.cover.data() + start;
            const float* base  = layers.base.data() + start;

            /* Nothing is worked out left and right of the part */
            size_t from = 0, to = width;
            while(from < width && cover[from] <= 0.0f) from++;
            while(to > from && cover[to - 1] <= 0.0f) to--;
            std::fill(pixels, pixels + from, 0u);
            std::fill(pixels + to, pixels + width, 0u);

            for(size_t x = from; x < to; x++) r[x] = base[x] * METAL.r;
            for(size_t x = from; x < to; x++) g[x] = base[x] * METAL.g;
            for(size_t x = from; x < to; x++) b[x] = base[x] * METAL.b;
            for(int k = 0; k < n; k += 4)
            {
                /* Four zones a time; past the last one, the first again in black */
                const float* glow[4];
                Rgb          c[4];
                for(int i = 0; i < 4; i++)
                {
                    const int z = lit[k + i < n ? k + i : 0];
                    glow[i]     = layers.glow[z].data() + start;
                    if(k + i < n) c[i] = Rgb{ zones[z].r * SPILL, zones[z].g * SPILL, zones[z].b * SPILL };
                }
                Add(r + from, glow, from, to - from, c[0].r, c[1].r, c[2].r, c[3].r);
                Add(g + from, glow, from, to - from, c[0].g, c[1].g, c[2].g, c[3].g);
                Add(b + from, glow, from, to - from, c[0].b, c[1].b, c[2].b, c[3].b);
            }

            /* The lights seen straight on */
            for(int k = 0; k < 2; k++)
            {
                const Direct* direct = layers.direct[k].data() + start;
                for(size_t x = from; x < to; x++)
                {
                    if(direct[x].seen <= 0.0f) continue;
                    const Rgb& c = glowing[direct[x].dev % LIGHTS][direct[x].place % PLACES];
                    r[x] += c.r * direct[x].seen;
                    g[x] += c.g * direct[x].seen;
                    b[x] += c.b * direct[x].seen;
                }
            }

            for(size_t x = from; x < to; x++)
            {
                const float most = std::max({ r[x], g[x], b[x] });
                if(most <= KNEE) continue;
                const float level = Level(most);
                r[x] *= level;
                g[x] *= level;
                b[x] *= level;
            }

            /* None of it is over 1 any more: straight to places in the table */
            for(size_t x = 0; x < width * 3; x++) step[x] = (int)(row[x] * STEPS + 0.5f);
            const int* red   = step.data();
            const int* green = red + width;
            const int* blue  = green + width;
            for(size_t x = from; x < to; x++)
            {
                const uint32_t a = (uint32_t)(std::min(1.0f, cover[x]) * 255.0f + 0.5f);
                if(a == 255)
                {
                    pixels[x] = 0xFF000000u | ((uint32_t)table[red[x]] << 16) | ((uint32_t)table[green[x]] << 8) | table[blue[x]];
                    continue;
                }
                const auto part = [a](uint32_t v) { return((v * a + 127) / 255); };
                pixels[x] = (cover[x] <= 0.0f) ? 0u : (a << 24) | (part(table[red[x]]) << 16) | (part(table[green[x]]) << 8) | part(table[blue[x]]);
            }
        }
    }
}
