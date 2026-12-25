/*---------------------------------------------------------*\
| LianLiWirelessEffects.cpp                                 |
|                                                           |
|   Effect rendering and RGB upload packing for Lian Li     |
|   wireless devices. Upload format adapted from the        |
|   lian-li-linux project (MIT, sgtaziz).                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <cmath>
#include "LianLiWirelessEffects.h"
#include "LianLiTinyuz.h"

namespace LianLiWireless
{

namespace
{
    const float PI_F = 3.14159265358979f;

    float Lerp(float a, float b, float t)
    {
        return(a + (b - a) * t);
    }

    float Frac(float v)
    {
        return(v - std::floor(v));
    }

    float Speed01(unsigned int speed)
    {
        return(std::min(100u, speed) / 100.0f);
    }

    Color Scale(const Color& c, float k)
    {
        k = (std::max)(0.0f, (std::min)(1.0f, k));
        return(Color{ (uint8_t)std::lround(c[0] * k),
                      (uint8_t)std::lround(c[1] * k),
                      (uint8_t)std::lround(c[2] * k) });
    }

    Color Hue(float h)
    {
        h = Frac(h) * 6.0f;
        int   sector = (int)h;
        float f      = h - sector;
        uint8_t up   = (uint8_t)std::lround(255.0f * f);
        uint8_t down = (uint8_t)std::lround(255.0f * (1.0f - f));

        switch(sector)
        {
            case 0:  return(Color{ 255, up,   0    });
            case 1:  return(Color{ down, 255, 0    });
            case 2:  return(Color{ 0,   255,  up   });
            case 3:  return(Color{ 0,   down, 255  });
            case 4:  return(Color{ up,  0,    255  });
            default: return(Color{ 255, 0,    down });
        }
    }

    /*-----------------------------------------------------*\
    | Small deterministic hash for twinkle placement, so    |
    | the same settings always produce the same upload      |
    \*-----------------------------------------------------*/
    uint32_t Hash(uint32_t x)
    {
        x ^= x >> 16;
        x *= 0x7feb352dU;
        x ^= x >> 15;
        x *= 0x846ca68bU;
        x ^= x >> 16;
        return(x);
    }

    /*-----------------------------------------------------*\
    | Fit a loop of period_ms into at most max_frames with  |
    | a frame interval of at least min_interval_ms          |
    \*-----------------------------------------------------*/
    void PlanLoop(float period_ms, unsigned int max_frames, unsigned int min_interval_ms, unsigned int& frames, unsigned int& interval_ms)
    {
        frames = (std::max)(2u, max_frames);
        interval_ms = (unsigned int)std::lround(period_ms / frames);

        if(interval_ms < min_interval_ms)
        {
            interval_ms = min_interval_ms;
            frames      = (std::max)(2u, (unsigned int)std::lround(period_ms / min_interval_ms));
        }
    }
}

namespace
{
    SceneRenderer& RendererSlot()
    {
        static SceneRenderer renderer;
        return(renderer);
    }

    std::vector<std::string>& SceneSlot()
    {
        static std::vector<std::string> scenes;
        return(scenes);
    }
}

void SetSceneRenderer(SceneRenderer renderer, const std::vector<std::string>& scenes)
{
    RendererSlot() = renderer;
    SceneSlot()    = scenes;
}

const SceneRenderer& GetSceneRenderer()
{
    return(RendererSlot());
}

const std::vector<std::string>& SceneNames()
{
    return(SceneSlot());
}

unsigned int RenderEffect(const EffectParams& params, const DeviceInfo& info, std::vector<Frame>& frames, unsigned int frame_budget)
{
    /*-----------------------------------------------------*\
    | Two colors: drawn in white, then each brightness is   |
    | how far that light is from the second to the first    |
    \*-----------------------------------------------------*/
    if(params.two_colors)
    {
        EffectParams shape = params;
        shape.two_colors   = false;
        shape.color        = { 255, 255, 255 };
        shape.brightness   = 100;

        const unsigned int interval = RenderEffect(shape, info, frames, frame_budget);

        for(Frame& frame : frames)
        {
            for(Color& light : frame)
            {
                const float lit = light[0] / 255.0f;

                for(size_t ch = 0; ch < light.size(); ch++)
                {
                    light[ch] = (uint8_t)std::lround(params.second[ch] + (params.color[ch] - params.second[ch]) * lit);
                }

                light = Scale(light, (std::min)(100u, params.brightness) / 100.0f);
            }
        }
        return(interval);
    }

    const unsigned int  leds        = info.total_leds;
    const float         bright      = (std::min)(100u, params.brightness) / 100.0f;
    const float         s           = Speed01(params.speed);
    const Color         base        = params.color;

    std::vector<LedPosition> pos    = BuildLedPositions(info);
    unsigned int groups = 1;
    for(const LedPosition& p : pos)
    {
        groups = (std::max)(groups, p.group + 1);
    }

    auto budget = [&](unsigned int wanted)
    {
        return(frame_budget > 0 ? (std::min)(wanted, frame_budget) : wanted);
    };

    frames.clear();

    switch(params.mode)
    {
        /*-------------------------------------------------*\
        | Single-frame effects                              |
        \*-------------------------------------------------*/
        case EFFECT_DIRECT:
        {
            Frame frame(leds, Color{ 0, 0, 0 });
            for(unsigned int i = 0; i < leds && i < params.per_led.size(); i++)
            {
                frame[i] = Scale(params.per_led[i], bright);
            }
            frames.push_back(frame);
            return(5000);
        }

        case EFFECT_STATIC:
            frames.push_back(Frame(leds, Scale(base, bright)));
            return(5000);

        case EFFECT_OFF:
            frames.push_back(Frame(leds, Color{ 0, 0, 0 }));
            return(5000);

        /*-------------------------------------------------*\
        | Breathing: smooth fade in and out                 |
        \*-------------------------------------------------*/
        case EFFECT_BREATHING:
        {
            unsigned int n, interval;
            PlanLoop(Lerp(7000.0f, 1600.0f, s), budget(160), 25, n, interval);

            for(unsigned int f = 0; f < n; f++)
            {
                float t = (float)f / n;
                float k = 0.5f - 0.5f * std::cos(2.0f * PI_F * t);
                frames.push_back(Frame(leds, Scale(base, bright * k * k)));
            }
            return(interval);
        }

        /*-------------------------------------------------*\
        | Flashing: on, then off                            |
        \*-------------------------------------------------*/
        case EFFECT_FLASHING:
        {
            unsigned int half = (unsigned int)std::lround(Lerp(1000.0f, 180.0f, s));
            frames.push_back(Frame(leds, Scale(base, bright)));
            frames.push_back(Frame(leds, Color{ 0, 0, 0 }));
            return(half);
        }

        /*-------------------------------------------------*\
        | Colour cycle: whole device shifts hue together    |
        \*-------------------------------------------------*/
        case EFFECT_SPECTRUM:
        {
            unsigned int n, interval;
            PlanLoop(Lerp(24000.0f, 3000.0f, s), budget(180), 25, n, interval);

            for(unsigned int f = 0; f < n; f++)
            {
                frames.push_back(Frame(leds, Scale(Hue((float)f / n), bright)));
            }
            return(interval);
        }

        /*-------------------------------------------------*\
        | Rainbow wave: a rainbow spins around every ring   |
        | and flows from one fan to the next                |
        \*-------------------------------------------------*/
        case EFFECT_RAINBOW:
        {
            unsigned int n, interval;
            PlanLoop(Lerp(9000.0f, 1500.0f, s), budget(96), 20, n, interval);

            for(unsigned int f = 0; f < n; f++)
            {
                float t = (float)f / n;
                Frame frame(leds);
                for(unsigned int i = 0; i < leds; i++)
                {
                    float offset = (float)pos[i].group / (float)groups;
                    frame[i] = Scale(Hue(pos[i].phase + offset - t), bright);
                }
                frames.push_back(frame);
            }
            return(interval);
        }

        /*-------------------------------------------------*\
        | Comet: a bright head with a fading tail runs      |
        | around each ring, fans slightly staggered         |
        \*-------------------------------------------------*/
        case EFFECT_COMET:
        {
            unsigned int n, interval;
            PlanLoop(Lerp(3200.0f, 700.0f, s), budget(64), 20, n, interval);

            const float tail = 0.38f;

            for(unsigned int f = 0; f < n; f++)
            {
                float t = (float)f / n;
                Frame frame(leds);
                for(unsigned int i = 0; i < leds; i++)
                {
                    float stagger = (float)pos[i].group * 0.18f;
                    float d       = Frac(t + stagger - pos[i].phase);
                    float k       = (d < tail) ? (1.0f - d / tail) : 0.0f;
                    frame[i] = Scale(base, bright * k * k);
                }
                frames.push_back(frame);
            }
            return(interval);
        }

        /*-------------------------------------------------*\
        | Starlight: dim base with random LEDs twinkling    |
        \*-------------------------------------------------*/
        /*-------------------------------------------------*\
        | Scene: the app's own renderer. Scenes drift and   |
        | never repeat, so the loop's last quarter fades    |
        | into its start and the wrap can't be seen         |
        \*-------------------------------------------------*/
        case EFFECT_SCENE:
        {
            const SceneRenderer& render = RendererSlot();
            if(!render)
            {
                break;
            }

            unsigned int n, interval;
            PlanLoop(16000.0f, budget(200), 50, n, interval);
            const double loop  = (double)n * interval / 1000.0;
            const double blend = loop * 0.25;

            for(unsigned int f = 0; f < n; f++)
            {
                double t = (double)f * interval / 1000.0;
                double w = (t > loop - blend) ? (t - (loop - blend)) / blend : 0.0;
                w = w * w * (3.0 - 2.0 * w);
                Frame frame(leds);
                for(unsigned int i = 0; i < leds; i++)
                {
                    Color a = render(params.scene, params.speed, t, pos[i].group, i, pos[i].phase);
                    if(w > 0.0)
                    {
                        Color b = render(params.scene, params.speed, t - loop, pos[i].group, i, pos[i].phase);
                        for(int ch = 0; ch < 3; ch++)
                        {
                            a[ch] = (uint8_t)std::lround(a[ch] + (b[ch] - a[ch]) * w);
                        }
                    }
                    frame[i] = Scale(a, bright);
                }
                frames.push_back(frame);
            }
            return(interval);
        }

        case EFFECT_STARLIGHT:
        {
            const unsigned int n        = budget(64);
            const unsigned int interval = (unsigned int)std::lround(Lerp(90.0f, 30.0f, s));
            const float        floor_k  = 0.06f;

            for(unsigned int f = 0; f < n; f++)
            {
                Frame frame(leds);
                for(unsigned int i = 0; i < leds; i++)
                {
                    uint32_t h      = Hash(i * 2654435761U + 17U);
                    /*-------------------------------------*\
                    | Period divides the loop so it repeats |
                    | seamlessly                            |
                    \*-------------------------------------*/
                    unsigned int period = (h & 1) ? n : (std::max)(2u, n / 2);
                    unsigned int start  = (h >> 8) % period;
                    float        x      = (float)((f + period - start) % period) / period;
                    float        spark  = (x < 0.35f) ? std::sin(PI_F * x / 0.35f) : 0.0f;
                    float        k      = floor_k + (1.0f - floor_k) * spark * spark * spark;
                    frame[i] = Scale(base, bright * k);
                }
                frames.push_back(frame);
            }
            return(interval);
        }
    }

    frames.push_back(Frame(leds, Color{ 0, 0, 0 }));
    return(5000);
}

bool BuildUpload(const std::vector<Frame>& frames, unsigned int interval_ms, unsigned int reverse_fan_leds, RgbUpload& upload)
{
    if(frames.empty() || frames.size() > RGB_MAX_FRAMES)
    {
        return(false);
    }

    const size_t led_count = frames[0].size();

    if(led_count == 0 || led_count > RGB_MAX_LEDS)
    {
        return(false);
    }

    interval_ms = (std::max)(1u, (std::min)(40959u, interval_ms));

    std::vector<uint8_t> raw;
    raw.reserve(frames.size() * led_count * 3);

    for(const Frame& frame : frames)
    {
        if(frame.size() != led_count)
        {
            return(false);
        }

        if(reverse_fan_leds > 0 && (led_count % reverse_fan_leds) == 0)
        {
            for(size_t fan = led_count / reverse_fan_leds; fan-- > 0;)
            {
                for(size_t i = 0; i < reverse_fan_leds; i++)
                {
                    const Color& c = frame[fan * reverse_fan_leds + i];
                    raw.insert(raw.end(), c.begin(), c.end());
                }
            }
        }
        else
        {
            for(const Color& c : frame)
            {
                raw.insert(raw.end(), c.begin(), c.end());
            }
        }
    }

    RgbUpload result;

    if(!LianLiTinyuzCompress(raw, result.compressed) || result.compressed.size() > RGB_MAX_COMPRESSED)
    {
        return(false);
    }

    uint32_t hundredths         = interval_ms * 160u;
    result.interval_ticks       = (uint16_t)(hundredths / 100u);
    result.interval_fraction    = (uint8_t)(hundredths % 100u);
    result.frame_count          = (uint16_t)frames.size();
    result.led_count            = (uint8_t)led_count;

    /*-----------------------------------------------------*\
    | FNV-1a over the payload and header fields identifies  |
    | the effect. The device reports it back, which tells   |
    | us whether it is still playing what we uploaded.      |
    \*-----------------------------------------------------*/
    uint32_t hash = 0x811C9DC5u;
    auto mix = [&hash](uint8_t b)
    {
        hash = (hash ^ b) * 0x01000193u;
    };

    for(uint8_t b : result.compressed)
    {
        mix(b);
    }
    mix((uint8_t)(result.interval_ticks >> 8));
    mix((uint8_t)(result.interval_ticks & 0xFF));
    mix(result.interval_fraction);
    mix((uint8_t)(result.frame_count >> 8));
    mix((uint8_t)(result.frame_count & 0xFF));
    mix(result.led_count);
    for(int i = 0; i < 5; i++)
    {
        mix(0);     /* secondary timing fields, unused */
    }

    result.effect_index[0] = (uint8_t)(hash >> 24) | 0x80;
    result.effect_index[1] = (uint8_t)(hash >> 16);
    result.effect_index[2] = (uint8_t)(hash >> 8);
    result.effect_index[3] = (uint8_t)(hash);

    upload = std::move(result);
    return(true);
}

bool BuildEffectUpload(const EffectParams& params, const DeviceInfo& info, RgbUpload& upload)
{
    unsigned int reverse = 0;
    if(info.right_attach && info.family == FAMILY_SL_INF)
    {
        reverse = info.leds_per_fan;
    }

    unsigned int budget = 0;

    for(int attempt = 0; attempt < 6; attempt++)
    {
        std::vector<Frame> frames;
        unsigned int interval = RenderEffect(params, info, frames, budget);

        if(BuildUpload(frames, interval, reverse, upload))
        {
            return(true);
        }

        /*-------------------------------------------------*\
        | Too big for device memory: halve the frame count  |
        \*-------------------------------------------------*/
        if(frames.size() <= 2)
        {
            break;
        }
        budget = (unsigned int)(std::max<size_t>)(2, frames.size() / 2);
    }

    return(false);
}

std::array<uint8_t, RF_DATA_SIZE> BuildUploadPacket(const RgbUpload& upload, const Mac& mac, const Mac& master, size_t index)
{
    std::array<uint8_t, RF_DATA_SIZE> packet = {};

    packet[0] = RF_SELECT;
    packet[1] = RF_SET_RGB;
    std::copy(mac.begin(), mac.end(), packet.begin() + 2);
    std::copy(master.begin(), master.end(), packet.begin() + 8);
    std::copy(upload.effect_index.begin(), upload.effect_index.end(), packet.begin() + 14);
    packet[18] = (uint8_t)index;
    packet[19] = (uint8_t)upload.PacketCount();

    if(index == 0)
    {
        uint32_t size = (uint32_t)upload.compressed.size();
        packet[20] = (uint8_t)(size >> 24);
        packet[21] = (uint8_t)(size >> 16);
        packet[22] = (uint8_t)(size >> 8);
        packet[23] = (uint8_t)(size);
        packet[25] = (uint8_t)(upload.frame_count >> 8);
        packet[26] = (uint8_t)(upload.frame_count);
        packet[27] = upload.led_count;
        packet[32] = (uint8_t)(upload.interval_ticks >> 8);
        packet[33] = (uint8_t)(upload.interval_ticks);
        packet[34] = upload.interval_fraction;
    }
    else
    {
        size_t offset = (index - 1) * RGB_CHUNK_BYTES;
        size_t end    = (std::min)(upload.compressed.size(), offset + RGB_CHUNK_BYTES);
        if(offset < end)
        {
            std::copy(upload.compressed.begin() + offset, upload.compressed.begin() + end, packet.begin() + 20);
        }
    }

    return(packet);
}

}
