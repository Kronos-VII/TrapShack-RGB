/*---------------------------------------------------------*\
| TrapShackLighting.cpp                                     |
|                                                           |
|   One-click lighting engine                               |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackLighting.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

/*---------------------------------------------------------*\
| Effect table.  Candidate names are tried in order and     |
| compared without case, spaces, dashes or underscores.     |
\*---------------------------------------------------------*/
static std::vector<TrapShackEffect> BuildEffects()
{
    std::vector<TrapShackEffect> effects;

    effects.push_back({ EFFECT_STATIC,    "static",    "Static",
                        "One solid color on every device.",
                        true,  false, -1,
                        { "Direct", "Custom", "Static" } });

    effects.push_back({ EFFECT_BREATHING, "breathing", "Breathing",
                        "Your color slowly fades in and out.",
                        true,  true,  EFFECT_STATIC,
                        { "Breathing", "Breath", "Breathe", "Pulse", "Pulsing", "Color Pulse", "Fading", "Fade" } });

    effects.push_back({ EFFECT_FLASH,     "flash",     "Strobe",
                        "Your color blinks on and off.",
                        true,  true,  EFFECT_BREATHING,
                        { "Flashing", "Flash", "Blink", "Blinking", "Strobe", "Strobing", "Double Flashing", "Double Flash" } });

    effects.push_back({ EFFECT_SPECTRUM,  "spectrum",  "Color Cycle",
                        "Every device smoothly cycles through all colors.",
                        false, true,  EFFECT_STATIC,
                        { "Spectrum Cycle", "Color Cycle", "Colour Cycle", "Spectrum", "Color Shift", "Cycle", "Neon", "Rainbow Cycle", "Color Morph" },
                        EFFECT_GROUP_SCENE });

    effects.push_back({ EFFECT_RAINBOW,   "rainbow",   "Rainbow",
                        "A rainbow that flows across your devices.",
                        false, true,  EFFECT_SPECTRUM,
                        { "Rainbow Wave", "Rainbow", "Rainbow Flow", "Rainbow Morph", "Color Wave", "Wave", "Spiral", "Rainbow Cycle" },
                        EFFECT_GROUP_SCENE });

    effects.push_back({ EFFECT_COMET,     "comet",     "Comet",
                        "Your color races along the LEDs.",
                        true,  true,  EFFECT_BREATHING,
                        { "Comet", "Meteor", "Chase", "Marquee", "Runway", "Snake" } });

    effects.push_back({ EFFECT_STARLIGHT, "starlight", "Starlight",
                        "Random LEDs twinkle in your color.",
                        true,  true,  EFFECT_BREATHING,
                        { "Starry Night", "Starlight", "Star", "Stars", "Twinkle", "Sparkle", "Raindrop", "Raindrops", "Rain", "Random" } });

    effects.push_back({ EFFECT_OFF,       "off",       "Off",
                        "Turns all lighting off.",
                        false, false, EFFECT_STATIC,
                        { "Off", "Turn Off", "Disable", "Disabled", "Lights Off" },
                        EFFECT_GROUP_NONE });

    /*-----------------------------------------------------*\
    | Newer effects. Most devices have no hardware version, |
    | so the sync engine draws them on anything with direct |
    | control; the rest get the closest built-in effect.    |
    \*-----------------------------------------------------*/
    effects.push_back({ EFFECT_HEARTBEAT, "heartbeat", "Pulse",
                        "A double pulse, like a heartbeat.",
                        true,  true,  EFFECT_BREATHING,
                        { "Heartbeat", "Heart Beat" } });

    effects.push_back({ EFFECT_WAVE,      "wave",      "Wave",
                        "Soft waves of your color roll across the LEDs.",
                        true,  true,  EFFECT_BREATHING,
                        { "Color Wave" } });

    effects.push_back({ EFFECT_SCANNER,   "scanner",   "Visor",
                        "A light sweeps back and forth.",
                        true,  true,  EFFECT_COMET,
                        { "Scanner", "Scan", "Visor", "Knight Rider", "Larson" } });

    TrapShackEffect aurora  = { EFFECT_AURORA, "aurora", "Aurora",
                                "Greens, teals and violets drifting like northern lights.",
                                false, true, EFFECT_SPECTRUM, {}, EFFECT_GROUP_SCENE };
    TrapShackEffect fire    = { EFFECT_FIRE,   "fire",   "Fire",
                                "Warm, flickering flames.",
                                false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0xFF, 0x30, 0x00) };
    TrapShackEffect ocean   = { EFFECT_OCEAN,  "ocean",  "Ocean",
                                "Deep blues and aqua rolling like waves.",
                                false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0x00, 0x60, 0xFF) };
    TrapShackEffect neon    = { EFFECT_NEON,   "neon",   "Neon",
                                "Hot pink, violet and electric blue.",
                                false, true, EFFECT_SPECTRUM, {}, EFFECT_GROUP_SCENE };
    TrapShackEffect sunset  = { EFFECT_SUNSET, "sunset", "Sunset",
                                "Orange, rose and purple, slowly blending.",
                                false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0xFF, 0x20, 0x40) };
    TrapShackEffect galaxy  = { EFFECT_GALAXY, "galaxy", "Galaxy",
                                "Deep space colors with twinkling stars.",
                                false, true, EFFECT_STARLIGHT, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0x80, 0x00, 0xFF) };
    TrapShackEffect dark    = { EFFECT_DARK_MATTER, "darkmatter", "Dark Matter",
                                "Deep violet swirling slowly, with magenta light and rare sparks.",
                                false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0x50, 0x00, 0xFF) };

    effects.push_back(aurora);
    effects.push_back(fire);
    effects.push_back(ocean);
    effects.push_back(neon);
    effects.push_back(sunset);
    effects.push_back(galaxy);
    effects.push_back(dark);

    effects.push_back({ EFFECT_RIPPLE,    "ripple",    "Ripple",
                        "Pulses of your color spread out from the middle.",
                        true,  true,  EFFECT_BREATHING,
                        { "Ripple", "Ripples", "Drop", "Water Drop" } });

    effects.push_back({ EFFECT_CANDLE,    "candle",    "Candle",
                        "Your color flickers gently, like a candle flame.",
                        true,  true,  EFFECT_BREATHING,
                        { "Candle", "Candlelight", "Flicker" } });

    effects.push_back({ EFFECT_CHASE,     "chase",     "Marquee",
                        "Lights march along in steps, like a marquee sign.",
                        true,  true,  EFFECT_COMET,
                        { "Theater Chase", "Theatre Chase", "Marquee", "Chase" } });

    effects.push_back({ EFFECT_RAIN,      "rain",      "Rain",
                        "Drops of your color fall along each device.",
                        true,  true,  EFFECT_STARLIGHT,
                        { "Rain", "Raindrop", "Raindrops", "Drip" } });

    effects.push_back({ EFFECT_ARCTIC, "arctic", "Arctic",
                        "Ice blue and white, shimmering like frost.",
                        false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0x60, 0xC0, 0xFF) });
    effects.push_back({ EFFECT_FOREST, "forest", "Forest",
                        "Deep greens with sunlight glinting through the leaves.",
                        false, true, EFFECT_BREATHING, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0x20, 0xC0, 0x40) });
    effects.push_back({ EFFECT_CANDY,  "candy",  "Candy",
                        "Soft pink, mint and lavender, slowly blending.",
                        false, true, EFFECT_SPECTRUM, {}, EFFECT_GROUP_SCENE, true, ToRGBColor(0xFF, 0x80, 0xD0) });

    effects.push_back({ EFFECT_GRADIENT, "gradient", "Gradient",
                        "Your color runs smoothly into its neighbor and back.",
                        true,  true,  EFFECT_BREATHING,
                        { "Gradient" } });

    effects.push_back({ EFFECT_METEOR,   "meteor",   "Meteor",
                        "Bright streaks shoot past at their own pace.",
                        true,  true,  EFFECT_COMET,
                        { "Meteor", "Meteor Shower", "Shooting Star" } });

    /*-----------------------------------------------------*\
    | Devices that play uploaded loops (Lian Li wireless)   |
    | offer the scenes as modes of these names, drawn by    |
    | the app's own renderer                                |
    \*-----------------------------------------------------*/
    for(TrapShackEffect* scene : { &effects[EFFECT_AURORA], &effects[EFFECT_FIRE], &effects[EFFECT_OCEAN], &effects[EFFECT_NEON],
                                   &effects[EFFECT_SUNSET], &effects[EFFECT_GALAXY], &effects[EFFECT_DARK_MATTER],
                                   &effects[EFFECT_ARCTIC], &effects[EFFECT_FOREST], &effects[EFFECT_CANDY] })
    {
        scene->candidates.insert(scene->candidates.begin(), "TrapShack " + scene->name);
    }

    return(effects);
}

const std::vector<TrapShackEffect>& TrapShackLighting::Effects()
{
    static const std::vector<TrapShackEffect> effects = BuildEffects();

    return(effects);
}

const TrapShackEffect& TrapShackLighting::Effect(int effect_id)
{
    const std::vector<TrapShackEffect>& effects = Effects();

    if((effect_id < 0) || (effect_id >= (int)effects.size()))
    {
        return(effects[EFFECT_STATIC]);
    }

    return(effects[effect_id]);
}

int TrapShackLighting::EffectFromKey(const std::string& key)
{
    for(const TrapShackEffect& effect : Effects())
    {
        if(effect.key == key)
        {
            return(effect.id);
        }
    }

    return(EFFECT_STATIC);
}

bool TrapShackLighting::TakesSecond(int effect_id)
{
    return(Effect(effect_id).uses_color && Effect(effect_id).uses_speed);
}

bool TrapShackLighting::HasDirection(int effect_id)
{
    switch(effect_id)
    {
        case EFFECT_RAINBOW:
        case EFFECT_COMET:
        case EFFECT_METEOR:
        case EFFECT_GRADIENT:
        case EFFECT_WAVE:
        case EFFECT_CHASE:
        case EFFECT_RAIN:
        case EFFECT_OCEAN:
            return(true);
        default:
            return(false);
    }
}

/*---------------------------------------------------------*\
| Helpers                                                   |
\*---------------------------------------------------------*/
static std::string NormalizeName(const std::string& name)
{
    std::string out;

    out.reserve(name.size());

    for(char c : name)
    {
        if((c == ' ') || (c == '-') || (c == '_'))
        {
            continue;
        }

        out.push_back((char)std::tolower((unsigned char)c));
    }

    return(out);
}

static unsigned int Lerp(unsigned int min_value, unsigned int max_value, int percent)
{
    percent = std::clamp(percent, 0, 100);

    long long range = (long long)max_value - (long long)min_value;
    long long value = (long long)min_value + (range * percent) / 100;

    return((unsigned int)value);
}

RGBColor TrapShackLighting::ScaleColor(RGBColor color, int percent)
{
    percent = std::clamp(percent, 0, 100);

    unsigned int red    = RGBGetRValue(color) * (unsigned int)percent / 100;
    unsigned int green  = RGBGetGValue(color) * (unsigned int)percent / 100;
    unsigned int blue   = RGBGetBValue(color) * (unsigned int)percent / 100;

    return(ToRGBColor(red, green, blue));
}

static bool ModeCanShowColor(RGBController* controller, int mode)
{
    unsigned int flags = controller->GetModeFlags((unsigned int)mode);

    return((flags & MODE_FLAG_HAS_PER_LED_COLOR) || (flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR));
}

static int FindModeForEffect(RGBController* controller, const TrapShackEffect& effect)
{
    unsigned int mode_count = controller->GetModeCount();

    /*-----------------------------------------------------*\
    | A solid colour prefers the device's own Static mode:  |
    | it reaches every header (some boards ignore Direct on |
    | 12V and Gen2 ARGB headers), lights every LED whatever |
    | the zone size, and holds with the app closed. A       |
    | Static that writes flash on every change is only used |
    | when nothing else can show a colour.                  |
    \*-----------------------------------------------------*/
    if(effect.id == EFFECT_STATIC)
    {
        for(unsigned int mode_idx = 0; mode_idx < mode_count; mode_idx++)
        {
            if((NormalizeName(controller->GetModeName(mode_idx)) == NormalizeName("Static"))
            && ModeCanShowColor(controller, (int)mode_idx)
            && !(controller->GetModeFlags(mode_idx) & MODE_FLAG_AUTOMATIC_SAVE))
            {
                return((int)mode_idx);
            }
        }
    }

    for(const std::string& candidate : effect.candidates)
    {
        std::string wanted = NormalizeName(candidate);

        for(unsigned int mode_idx = 0; mode_idx < mode_count; mode_idx++)
        {
            if(NormalizeName(controller->GetModeName(mode_idx)) != wanted)
            {
                continue;
            }

            /*---------------------------------------------*\
            | Solid colour needs a mode that can take one   |
            \*---------------------------------------------*/
            if((effect.id == EFFECT_STATIC) && !ModeCanShowColor(controller, (int)mode_idx))
            {
                continue;
            }

            return((int)mode_idx);
        }
    }

    return(-1);
}

int TrapShackLighting::FindMode(RGBController* controller, int effect_id, int* resolved_effect)
{
    bool visited[EFFECT_COUNT] = { false };
    int  current               = effect_id;

    /*-----------------------------------------------------*\
    | WLED: a static colour uses WLED's own Solid effect,   |
    | so it holds with the PC off instead of needing a      |
    | live stream                                           |
    \*-----------------------------------------------------*/
    if(effect_id == EFFECT_STATIC && controller->GetLocation().rfind("WLED:", 0) == 0)
    {
        for(unsigned int i = 0; i < controller->GetModeCount(); i++)
        {
            if(controller->GetModeName(i) == "Static")
            {
                if(resolved_effect != nullptr)
                {
                    *resolved_effect = EFFECT_STATIC;
                }
                return((int)i);
            }
        }
    }

    while((current >= 0) && (current < EFFECT_COUNT) && !visited[current])
    {
        visited[current] = true;

        int mode = FindModeForEffect(controller, Effect(current));

        if(mode >= 0)
        {
            if(resolved_effect != nullptr)
            {
                *resolved_effect = current;
            }

            return(mode);
        }

        current = Effect(current).fallback;
    }

    if(resolved_effect != nullptr)
    {
        *resolved_effect = -1;
    }

    return(-1);
}

int TrapShackLighting::NativeSupportCount(const std::vector<RGBController*>& controllers, int effect_id)
{
    int count = 0;

    for(RGBController* controller : controllers)
    {
        int resolved = -1;

        if((FindMode(controller, effect_id, &resolved) >= 0) && (resolved == effect_id))
        {
            count++;
        }
    }

    return(count);
}

std::string TrapShackLighting::ControllerKey(RGBController* controller)
{
    std::string location = controller->GetLocation();

    /*-----------------------------------------------------*\
    | HID paths change between boots, the serial does not   |
    \*-----------------------------------------------------*/
    if(location.rfind("HID: ", 0) == 0)
    {
        location = controller->GetSerial();
    }

    return(controller->GetName() + "@" + location);
}

/*---------------------------------------------------------*\
| Apply                                                     |
\*---------------------------------------------------------*/
void TrapShackLighting::Apply(RGBController* controller, const TrapShackLightingState& state, ApplyPhase phase)
{
    if((controller == nullptr) || (controller->GetModeCount() == 0))
    {
        return;
    }

    int resolved    = -1;
    int mode        = FindMode(controller, state.effect, &resolved);

    if(mode < 0)
    {
        return;
    }

    unsigned int flags = controller->GetModeFlags((unsigned int)mode);

    /*-----------------------------------------------------*\
    | Modes that save themselves to the device's memory are |
    | only written on release, never while dragging, to     |
    | avoid wearing out the device's flash                  |
    \*-----------------------------------------------------*/
    if((phase == APPLY_LIVE) && (flags & MODE_FLAG_AUTOMATIC_SAVE))
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Off falls back to black on devices with no off mode   |
    \*-----------------------------------------------------*/
    RGBColor    color       = state.color;
    bool        uses_color  = Effect(resolved).uses_color;
    const bool  two_colors  = state.two_colors && TakesSecond(state.effect) && TakesSecond(resolved);
    RGBColor    second      = state.second;

    /*-----------------------------------------------------*\
    | A scene shown as its fallback (Fire as an orange      |
    | breathe) uses the scene's own colour                  |
    \*-----------------------------------------------------*/
    if(Effect(state.effect).has_scene_color)
    {
        color = Effect(state.effect).scene_color;
    }

    if(state.effect == EFFECT_OFF)
    {
        color       = ToRGBColor(0, 0, 0);
        uses_color  = (resolved != EFFECT_OFF);
    }

    /*-----------------------------------------------------*\
    | Brightness: use the device's own control when it has  |
    | one, otherwise dim the colour itself                  |
    \*-----------------------------------------------------*/
    if(flags & MODE_FLAG_HAS_BRIGHTNESS)
    {
        controller->SetModeBrightness((unsigned int)mode,
            Lerp(controller->GetModeBrightnessMin((unsigned int)mode), controller->GetModeBrightnessMax((unsigned int)mode), state.brightness));
    }
    else
    {
        color  = ScaleColor(color, state.brightness);
        second = ScaleColor(second, state.brightness);
    }

    if(flags & MODE_FLAG_HAS_SPEED)
    {
        controller->SetModeSpeed((unsigned int)mode,
            Lerp(controller->GetModeSpeedMin((unsigned int)mode), controller->GetModeSpeedMax((unsigned int)mode), state.speed));
    }

    if((flags & MODE_FLAG_HAS_DIRECTION_LR) && HasDirection(resolved))
    {
        controller->SetModeDirection((unsigned int)mode, state.reverse ? MODE_DIRECTION_RIGHT : MODE_DIRECTION_LEFT);
    }

    /*-----------------------------------------------------*\
    | A mode keeps its place for a second color, so devices |
    | go by whether the two differ. Two that are alike do   |
    | by the least there is, which nobody sees              |
    \*-----------------------------------------------------*/
    if(two_colors && (second == color))
    {
        second ^= ToRGBColor(0, 0, 1);
    }

    /*-----------------------------------------------------*\
    | Colours                                               |
    \*-----------------------------------------------------*/
    unsigned int color_mode = controller->GetModeColorMode((unsigned int)mode);

    if(uses_color)
    {
        if(flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR)
        {
            color_mode = MODE_COLORS_MODE_SPECIFIC;

            unsigned int       color_count = controller->GetModeColorsCount((unsigned int)mode);
            const unsigned int least       = two_colors ? 2u : 1u;

            if(color_count < least)
            {
                unsigned int wanted = (std::max)(least, controller->GetModeColorsMin((unsigned int)mode));

                if(wanted <= controller->GetModeColorsMax((unsigned int)mode))
                {
                    controller->SetModeColorsCount((unsigned int)mode, wanted);
                }

                color_count = controller->GetModeColorsCount((unsigned int)mode);
            }

            for(unsigned int color_idx = 0; color_idx < color_count; color_idx++)
            {
                controller->SetModeColor((unsigned int)mode, color_idx, (two_colors && (color_idx % 2 == 1)) ? second : color);
            }
        }
        else if(flags & MODE_FLAG_HAS_PER_LED_COLOR)
        {
            color_mode = MODE_COLORS_PER_LED;
            controller->SetAllColors(color);
        }
    }
    else if(flags & MODE_FLAG_HAS_RANDOM_COLOR)
    {
        /*-------------------------------------------------*\
        | Rainbow style effects: let the device pick its    |
        | own colours when it can                           |
        \*-------------------------------------------------*/
        color_mode = MODE_COLORS_RANDOM;
    }

    controller->SetModeColorMode((unsigned int)mode, color_mode);

    /*-----------------------------------------------------*\
    | Per-zone overrides from the device page would fight   |
    | the one-click look, put zones back on the device mode |
    \*-----------------------------------------------------*/
    if((phase == APPLY_FINAL) && controller->SupportsPerZoneModes())
    {
        for(unsigned int zone_idx = 0; zone_idx < controller->GetZoneCount(); zone_idx++)
        {
            if(controller->GetZoneActiveMode(zone_idx) != -1)
            {
                controller->SetZoneActiveMode(zone_idx, -1);
            }
        }
    }

    /*-----------------------------------------------------*\
    | SetActiveMode queues the mode write on the device's   |
    | own thread, so this never blocks the interface        |
    \*-----------------------------------------------------*/
    controller->SetActiveMode(mode);

    if(color_mode == MODE_COLORS_PER_LED)
    {
        controller->UpdateLEDs();
    }
}

std::string TrapShackKept::Of(RGBController* controller)
{
    const int active = controller->GetActiveMode();

    if((active < 0) || ((unsigned int)active >= controller->GetModeCount()))
    {
        return(std::string());
    }

    const unsigned int    mode = (unsigned int)active;
    std::vector<RGBColor> colors;
    std::vector<RGBColor> leds;
    std::vector<int>      zones;

    colors.reserve(controller->GetModeColorsCount(mode));
    leds.reserve(controller->GetLEDCount());
    zones.reserve(controller->GetZoneCount());

    for(unsigned int idx = 0; idx < controller->GetModeColorsCount(mode); idx++)
    {
        colors.push_back(controller->GetModeColor(mode, idx));
    }

    for(unsigned int idx = 0; idx < controller->GetLEDCount(); idx++)
    {
        leds.push_back(controller->GetColor(idx));
    }

    for(unsigned int idx = 0; controller->SupportsPerZoneModes() && (idx < controller->GetZoneCount()); idx++)
    {
        zones.push_back(controller->GetZoneActiveMode(idx));
    }

    const nlohmann::json kept =
    {
        { "mode",       controller->GetModeName(mode)       },
        { "color_mode", controller->GetModeColorMode(mode)  },
        { "brightness", controller->GetModeBrightness(mode) },
        { "speed",      controller->GetModeSpeed(mode)      },
        { "direction",  controller->GetModeDirection(mode)  },
        { "colors",     colors                              },
        { "leds",       leds                                },
        { "zones",      zones                               },
    };

    return(kept.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

void TrapShackKept::PutBack(const std::string& kept, RGBController* controller)
{
    int                   mode = -1;
    unsigned int          color_mode = 0, brightness = 0, speed = 0, direction = 0;
    std::vector<RGBColor> colors;
    std::vector<RGBColor> leds;
    std::vector<int>      zones;

    /*-----------------------------------------------------*\
    | All of it is read before anything is written          |
    \*-----------------------------------------------------*/
    try
    {
        const nlohmann::json from = nlohmann::json::parse(kept);
        const std::string    name = from.at("mode").get<std::string>();

        for(unsigned int idx = 0; idx < controller->GetModeCount(); idx++)
        {
            if(controller->GetModeName(idx) == name)
            {
                mode = (int)idx;
                break;
            }
        }

        color_mode = from.at("color_mode").get<unsigned int>();
        brightness = from.at("brightness").get<unsigned int>();
        speed      = from.at("speed").get<unsigned int>();
        direction  = from.at("direction").get<unsigned int>();
        colors     = from.at("colors").get<std::vector<RGBColor>>();
        leds       = from.at("leds").get<std::vector<RGBColor>>();
        zones      = from.at("zones").get<std::vector<int>>();
    }
    catch(const nlohmann::json::exception&)
    {
        return;
    }

    if(mode < 0)
    {
        return;
    }

    controller->SetModeBrightness((unsigned int)mode, brightness);
    controller->SetModeSpeed((unsigned int)mode, speed);
    controller->SetModeDirection((unsigned int)mode, direction);
    controller->SetModeColorsCount((unsigned int)mode, (unsigned int)colors.size());

    for(unsigned int idx = 0; (idx < colors.size()) && (idx < controller->GetModeColorsCount((unsigned int)mode)); idx++)
    {
        controller->SetModeColor((unsigned int)mode, idx, colors[idx]);
    }

    for(unsigned int idx = 0; (idx < leds.size()) && (idx < controller->GetLEDCount()); idx++)
    {
        controller->SetColor(idx, leds[idx]);
    }

    controller->SetModeColorMode((unsigned int)mode, color_mode);
    controller->SetActiveMode(mode);

    for(unsigned int idx = 0; controller->SupportsPerZoneModes() && (idx < zones.size()) && (idx < controller->GetZoneCount()); idx++)
    {
        if(zones[idx] != -1)
        {
            controller->SetZoneActiveMode(idx, zones[idx]);
        }
    }

    if(color_mode == MODE_COLORS_PER_LED)
    {
        controller->UpdateLEDs();
    }
}

int TrapShackBlink::Mode(RGBController* controller)
{
    for(unsigned int idx = 0; idx < controller->GetModeCount(); idx++)
    {
        const unsigned int flags = controller->GetModeFlags(idx);

        if((NormalizeName(controller->GetModeName(idx)) == "direct") && (flags & MODE_FLAG_HAS_PER_LED_COLOR) && !(flags & MODE_FLAG_AUTOMATIC_SAVE))
        {
            return((int)idx);
        }
    }

    int       resolved  = -1;
    const int solid     = TrapShackLighting::FindMode(controller, EFFECT_STATIC, &resolved);

    if((solid < 0) || (resolved != EFFECT_STATIC))
    {
        return(-1);
    }

    const unsigned int flags = controller->GetModeFlags((unsigned int)solid);

    return((flags & (MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_MODE_SPECIFIC_COLOR)) && !(flags & MODE_FLAG_AUTOMATIC_SAVE) ? solid : -1);
}

TrapShackBlink::TrapShackBlink(RGBController* device) :
    controller(device),
    mode(Mode(device)),
    active(device->GetActiveMode()),
    color_mode(device->GetModeColorMode((unsigned int)mode)),
    brightness(device->GetModeBrightness((unsigned int)mode))
{
    for(unsigned int idx = 0; idx < controller->GetModeColorsCount((unsigned int)mode); idx++)
    {
        mode_colors.push_back(controller->GetModeColor((unsigned int)mode, idx));
    }

    for(unsigned int idx = 0; idx < controller->GetLEDCount(); idx++)
    {
        led_colors.push_back(controller->GetColor(idx));
    }

    for(unsigned int idx = 0; idx < controller->GetZoneCount(); idx++)
    {
        zone_modes.push_back(controller->SupportsPerZoneModes() ? controller->GetZoneActiveMode(idx) : -1);

        if(zone_modes.back() != -1)
        {
            controller->SetZoneActiveMode(idx, -1);
        }
    }
}

void TrapShackBlink::Show(bool lit)
{
    const RGBColor     color    = lit ? ToRGBColor(255, 255, 255) : ToRGBColor(0, 0, 0);
    const unsigned int flags    = controller->GetModeFlags((unsigned int)mode);
    const bool         per_led  = flags & MODE_FLAG_HAS_PER_LED_COLOR;

    if(flags & MODE_FLAG_HAS_BRIGHTNESS)
    {
        controller->SetModeBrightness((unsigned int)mode, controller->GetModeBrightnessMax((unsigned int)mode));
    }

    if(per_led)
    {
        controller->SetAllColors(color);
    }
    else
    {
        if(controller->GetModeColorsCount((unsigned int)mode) == 0)
        {
            controller->SetModeColorsCount((unsigned int)mode, (std::max)(1u, controller->GetModeColorsMin((unsigned int)mode)));
        }

        for(unsigned int idx = 0; idx < controller->GetModeColorsCount((unsigned int)mode); idx++)
        {
            controller->SetModeColor((unsigned int)mode, idx, color);
        }
    }

    controller->SetModeColorMode((unsigned int)mode, per_led ? MODE_COLORS_PER_LED : MODE_COLORS_MODE_SPECIFIC);

    if(!per_led || (controller->GetActiveMode() != mode))
    {
        controller->SetActiveMode(mode);
    }

    if(per_led)
    {
        controller->UpdateLEDs();
    }
}

void TrapShackBlink::PutBack()
{
    if(controller->GetModeFlags((unsigned int)mode) & MODE_FLAG_HAS_BRIGHTNESS)
    {
        controller->SetModeBrightness((unsigned int)mode, brightness);
    }

    if(controller->GetModeColorsCount((unsigned int)mode) != mode_colors.size())
    {
        controller->SetModeColorsCount((unsigned int)mode, (unsigned int)mode_colors.size());
    }

    for(unsigned int idx = 0; idx < mode_colors.size(); idx++)
    {
        controller->SetModeColor((unsigned int)mode, idx, mode_colors[idx]);
    }

    for(unsigned int idx = 0; idx < led_colors.size(); idx++)
    {
        controller->SetColor(idx, led_colors[idx]);
    }

    controller->SetModeColorMode((unsigned int)mode, color_mode);
    controller->SetActiveMode(active);

    for(unsigned int idx = 0; idx < zone_modes.size(); idx++)
    {
        if(zone_modes[idx] != -1)
        {
            controller->SetZoneActiveMode(idx, zone_modes[idx]);
        }
    }

    if((active >= 0) && (controller->GetModeColorMode((unsigned int)active) == MODE_COLORS_PER_LED))
    {
        controller->UpdateLEDs();
    }
}
