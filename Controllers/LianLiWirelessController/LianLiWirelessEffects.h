/*---------------------------------------------------------*\
| LianLiWirelessEffects.h                                   |
|                                                           |
|   Builds looping RGB animations for Lian Li wireless      |
|   devices. Each effect is rendered once, compressed and   |
|   uploaded; the device then plays it by itself, so a      |
|   running effect costs no CPU at all.                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "LianLiWirelessProtocol.h"

namespace LianLiWireless
{
    typedef std::array<uint8_t, 3>  Color;
    typedef std::vector<Color>      Frame;

    enum EffectMode
    {
        EFFECT_DIRECT       = 0,
        EFFECT_STATIC       = 1,
        EFFECT_BREATHING    = 2,
        EFFECT_FLASHING     = 3,
        EFFECT_SPECTRUM     = 4,
        EFFECT_RAINBOW      = 5,
        EFFECT_COMET        = 6,
        EFFECT_STARLIGHT    = 7,
        EFFECT_OFF          = 8,
        EFFECT_SCENE        = 9,    /* drawn by the app's renderer  */
    };

    struct EffectParams
    {
        EffectMode          mode        = EFFECT_STATIC;
        Color               color       = { 255, 0, 0 };
        bool                two_colors  = false;            /* what would be dark shows the second */
        Color               second      = { 0, 0, 255 };
        unsigned int        speed       = 50;   /* 0 (slow) - 100 (fast)    */
        unsigned int        brightness  = 100;  /* 0 - 100                  */
        std::vector<Color>  per_led;            /* EFFECT_DIRECT only       */
        std::string         scene;              /* EFFECT_SCENE only        */
    };

    /*-----------------------------------------------------*\
    | Scenes (Aurora, Galaxy...) are drawn by the app, so   |
    | the fans show exactly what the app previews. The app |
    | registers its renderer at start-up; without one the  |
    | scene modes are simply not offered.                  |
    | position runs 0-1 around a ring, group is the fan.   |
    \*-----------------------------------------------------*/
    typedef std::function<Color(const std::string& scene, unsigned int speed, double seconds, unsigned int group, unsigned int led, float position)> SceneRenderer;

    void                        SetSceneRenderer(SceneRenderer renderer, const std::vector<std::string>& scenes);
    const SceneRenderer&        GetSceneRenderer();
    const std::vector<std::string>& SceneNames();

    /*-----------------------------------------------------*\
    | A compressed animation ready to be sent               |
    \*-----------------------------------------------------*/
    struct RgbUpload
    {
        std::vector<uint8_t>    compressed;
        uint16_t                frame_count         = 0;
        uint8_t                 led_count           = 0;
        uint16_t                interval_ticks      = 0;
        uint8_t                 interval_fraction   = 0;
        std::array<uint8_t, 4>  effect_index        = {};

        size_t PacketCount() const
        {
            return (compressed.size() + RGB_CHUNK_BYTES - 1) / RGB_CHUNK_BYTES + 1;
        }
    };

    /*-----------------------------------------------------*\
    | Render an effect to frames. Returns the frame         |
    | interval in milliseconds.                             |
    \*-----------------------------------------------------*/
    unsigned int RenderEffect(const EffectParams& params, const DeviceInfo& info, std::vector<Frame>& frames, unsigned int frame_budget = 0);

    /*-----------------------------------------------------*\
    | Compress frames into an upload. Fails if the frames   |
    | are invalid or do not fit in device memory.           |
    \*-----------------------------------------------------*/
    bool BuildUpload(const std::vector<Frame>& frames, unsigned int interval_ms, unsigned int reverse_fan_leds, RgbUpload& upload);

    /*-----------------------------------------------------*\
    | Render + compress, reducing frames until it fits      |
    \*-----------------------------------------------------*/
    bool BuildEffectUpload(const EffectParams& params, const DeviceInfo& info, RgbUpload& upload);

    /*-----------------------------------------------------*\
    | One 240-byte RF frame of an upload (0 = header)       |
    \*-----------------------------------------------------*/
    std::array<uint8_t, RF_DATA_SIZE> BuildUploadPacket(const RgbUpload& upload, const Mac& mac, const Mac& master, size_t index);
}
