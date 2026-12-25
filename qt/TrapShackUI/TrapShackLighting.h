/*---------------------------------------------------------*\
| TrapShackLighting.h                                       |
|                                                           |
|   One-click lighting engine.  Maps simple effects         |
|   (Static, Breathing, Rainbow...) onto each device's own  |
|   hardware modes so the lighting runs on the devices      |
|   themselves and costs the PC nothing once applied.       |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>
#include "RGBController.h"

enum TrapShackEffectId
{
    EFFECT_STATIC,
    EFFECT_BREATHING,
    EFFECT_FLASH,
    EFFECT_SPECTRUM,
    EFFECT_RAINBOW,
    EFFECT_COMET,
    EFFECT_STARLIGHT,
    EFFECT_OFF,
    EFFECT_HEARTBEAT,
    EFFECT_WAVE,
    EFFECT_SCANNER,
    EFFECT_AURORA,
    EFFECT_FIRE,
    EFFECT_OCEAN,
    EFFECT_NEON,
    EFFECT_SUNSET,
    EFFECT_GALAXY,
    EFFECT_DARK_MATTER,
    EFFECT_RIPPLE,
    EFFECT_CANDLE,
    EFFECT_CHASE,
    EFFECT_RAIN,
    EFFECT_ARCTIC,
    EFFECT_FOREST,
    EFFECT_CANDY,
    EFFECT_GRADIENT,
    EFFECT_METEOR,
    EFFECT_COUNT
};

/*---------------------------------------------------------*\
| Where an effect is shown on the Effects page              |
\*---------------------------------------------------------*/
enum TrapShackEffectGroup
{
    EFFECT_GROUP_COLOR,     /* uses the colour you picked     */
    EFFECT_GROUP_SCENE,     /* brings its own colours         */
    EFFECT_GROUP_NONE       /* Off: a button, not a tile      */
};

struct TrapShackEffect
{
    int                         id;
    std::string                 key;            /* stable id for settings   */
    std::string                 name;           /* label on the tile        */
    std::string                 description;    /* tooltip                  */
    bool                        uses_color;
    bool                        uses_speed;
    int                         fallback;       /* effect to try next, -1   */
    std::vector<std::string>    candidates;     /* hardware mode names      */
    int                         group       = EFFECT_GROUP_COLOR;

    /*-----------------------------------------------------*\
    | Scenes have no hardware version: the sync engine      |
    | draws them. A device it can't draw gets the fallback  |
    | effect in this colour instead.                        |
    \*-----------------------------------------------------*/
    bool                        has_scene_color = false;
    RGBColor                    scene_color     = 0;
};

struct TrapShackLightingState
{
    int                         effect      = EFFECT_STATIC;
    RGBColor                    color       = ToRGBColor(0xFF, 0x00, 0x00);
    int                         brightness  = 100;  /* 0-100 */
    int                         speed       = 50;   /* 0-100 */
    bool                        reverse     = false;    /* moving effects run the other way */
    bool                        two_colors  = false;    /* an effect in your color runs between it and the second */
    RGBColor                    second      = ToRGBColor(0x00, 0x00, 0xFF);
};

class TrapShackLighting
{
public:
    enum ApplyPhase
    {
        APPLY_LIVE,     /* while dragging: skip modes that write flash  */
        APPLY_FINAL     /* on release / click: apply everything         */
    };

    static const std::vector<TrapShackEffect>&  Effects();
    static const TrapShackEffect&               Effect(int effect_id);
    static int                                  EffectFromKey(const std::string& key);

    /*-----------------------------------------------------*\
    | Whether an effect travels along the LEDs, so running  |
    | it the other way looks different                      |
    \*-----------------------------------------------------*/
    static bool                                 HasDirection(int effect_id);

    /*-----------------------------------------------------*\
    | Find the hardware mode a device should use for an     |
    | effect.  Falls back to the closest effect the device  |
    | does have.  Returns -1 if nothing usable exists.      |
    \*-----------------------------------------------------*/
    static int                                  FindMode(RGBController* controller, int effect_id, int* resolved_effect);

    /*-----------------------------------------------------*\
    | Whether an effect can run between two colors: one     |
    | that moves in the color you picked                    |
    \*-----------------------------------------------------*/
    static bool                                 TakesSecond(int effect_id);

    static void                                 Apply(RGBController* controller, const TrapShackLightingState& state, ApplyPhase phase);

    /*-----------------------------------------------------*\
    | Number of devices that run an effect natively         |
    \*-----------------------------------------------------*/
    static int                                  NativeSupportCount(const std::vector<RGBController*>& controllers, int effect_id);

    /*-----------------------------------------------------*\
    | Stable-ish key used to remember excluded devices      |
    \*-----------------------------------------------------*/
    static std::string                          ControllerKey(RGBController* controller);

    static RGBColor                             ScaleColor(RGBColor color, int percent);
};

/*---------------------------------------------------------*\
| How one device is lit, as text that can be kept in the    |
| settings: a device with its own colors goes dark with the |
| rest, and is then exactly as it was. Putting back what    |
| doesn't fit the device changes nothing                    |
\*---------------------------------------------------------*/
class TrapShackKept
{
public:
    static std::string                          Of(RGBController* controller);
    static void                                 PutBack(const std::string& kept, RGBController* controller);
};

/*---------------------------------------------------------*\
| Blinks one device, so it can be told from others like it. |
| Keeps how it was from the start, and puts that back       |
\*---------------------------------------------------------*/
class TrapShackBlink
{
public:
    /*-----------------------------------------------------*\
    | The mode it blinks in, or -1: never one that is       |
    | written to the device's own memory                    |
    \*-----------------------------------------------------*/
    static int                                  Mode(RGBController* controller);

    explicit TrapShackBlink(RGBController* device);

    void                                        Show(bool lit);
    void                                        PutBack();

private:
    RGBController*                              controller;
    int                                         mode;
    int                                         active;
    unsigned int                                color_mode;
    unsigned int                                brightness;
    std::vector<RGBColor>                       mode_colors;
    std::vector<RGBColor>                       led_colors;
    std::vector<int>                            zone_modes;
};
