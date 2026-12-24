/*---------------------------------------------------------*\
| TrapShackFanProfile.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanProfile.h"

#include <algorithm>
#include <string>

using nlohmann::json;

static std::string Text(const json& object, const char* key)
{
    const auto found = object.find(key);
    return(found != object.end() && found->is_string() ? found->get<std::string>() : std::string());
}

static bool On(const json& object, const char* key)
{
    const auto found = object.find(key);
    return(found != object.end() && found->is_boolean() && found->get<bool>());
}

/* One of the curves TrapShack brings, which a fan can have for itself */
static bool HasCurve(const std::string& preset)
{
    return(preset == "quiet" || preset == "balanced" || preset == "performance");
}

static bool IsCurve(const json& curve)
{
    return(curve.is_array() && curve.size() >= 2 && std::all_of(curve.begin(), curve.end(), [](const json& point)
    {
        return(point.is_array() && point.size() == 2 && point[0].is_number() && point[1].is_number());
    }));
}

/* The fan with this name in a status or a kept profile */
static const json* FanIn(const json& holder, const std::string& id)
{
    for(const json& fan : holder["fans"])
    {
        if(fan.is_object() && Text(fan, "id") == id)
        {
            return(&fan);
        }
    }
    return(nullptr);
}

/* What has to change for this fan. settled: its mode is still the one in now */
static json FanChanges(const json& kept, const json& now, const std::string& now_mode, const std::string& now_preset, bool settled)
{
    const std::string mode    = Text(kept, "mode");
    const std::string preset  = Text(kept, "preset");
    const std::string source  = Text(kept, "source");
    const bool        moved   = !settled || mode != now_mode;
    json              changes = json::object();

    if(mode == "curve")
    {
        const json curve = kept.value("curve", json());

        if(IsCurve(curve) && (moved || curve != now.value("curve", json()) || source != Text(now, "source")))
        {
            changes = { { "mode", mode }, { "curve", curve } };
            if(!source.empty()) changes["source"] = source;
        }
    }
    else if(mode == "fixed")
    {
        const json fixed = kept.value("fixed", json());

        if(fixed.is_number() && (moved || fixed != now.value("fixed", json())))
        {
            changes = { { "mode", mode }, { "fixed", fixed } };
        }
    }
    else if(mode == "auto")
    {
        if(moved) changes["mode"] = mode;
    }
    else if(mode == "preset")
    {
        if(moved) changes["mode"] = mode;
        if(HasCurve(preset) && (!settled || preset != now_preset)) changes["preset"] = preset;
        if(!source.empty() && source != Text(now, "source")) changes["source"] = source;
    }
    return(changes);
}

bool TrapShackFanProfile::Running(const json& status)
{
    return(status.is_object() && On(status, "ok") && On(status, "ready") && On(status, "enabled") && status.contains("fans") && status["fans"].is_array()
           && !status["fans"].empty());
}

json TrapShackFanProfile::Keep(const json& status)
{
    if(!Running(status))
    {
        return(json());
    }

    json fans = json::array();

    for(const json& fan : status["fans"])
    {
        json kept = json::object();
        for(const char* key : { "id", "mode", "preset", "level", "source", "fixed", "curve" })
        {
            if(fan.contains(key)) kept[key] = fan[key];
        }
        fans.push_back(kept);
    }

    return(json{ { "preset", Text(status, "preset") }, { "sync_rpm", On(status, "sync_rpm") }, { "fans", fans } });
}

std::vector<json> TrapShackFanProfile::Commands(const json& kept, const json& status)
{
    std::vector<json> commands;

    if(!Running(status) || !kept.is_object() || !kept.contains("fans") || !kept["fans"].is_array())
    {
        return(commands);
    }

    const std::string preset = Text(kept, "preset");
    const bool        custom = preset == "custom";

    if(!custom && !HasCurve(preset) && preset != "full")
    {
        return(commands);
    }

    const bool changed = preset != Text(status, "preset");

    if(changed)
    {
        commands.push_back({ { "cmd", "set" }, { "preset", preset } });
    }

    if(On(kept, "sync_rpm") != On(status, "sync_rpm"))
    {
        commands.push_back({ { "cmd", "set" }, { "sync_rpm", On(kept, "sync_rpm") } });
    }

    for(const json& fan : kept["fans"])
    {
        const std::string id  = fan.is_object() ? Text(fan, "id") : std::string();
        const json*       now = id.empty() ? nullptr : FanIn(status, id);

        if(now == nullptr)
        {
            continue;
        }

        /* A preset puts every fan on it but those left to the motherboard.
           Custom gives each fan back a setting that can't be known here.
           Neither touches a pump or VRM fan, and whether TrapShack runs one
           at all is never up to a profile */
        const bool  part       = On(*now, "part");
        std::string mode_now   = Text(*now, "mode");
        std::string preset_now = Text(*now, "preset");

        if(part && (mode_now == "auto" || Text(fan, "mode") == "auto"))
        {
            continue;
        }

        if(changed && !custom && !part)
        {
            mode_now   = mode_now == "auto" ? "auto" : "preset";
            preset_now = preset;
        }

        json changes = FanChanges(fan, *now, mode_now, preset_now, part || !(changed && custom));

        /* A preset puts its quiet speed aside, so that goes with it */
        const json level = fan.value("level", json());
        if(part && level.is_number() && Text(fan, "mode") == "preset" && HasCurve(Text(fan, "preset")) && (changes.contains("preset") || level != now->value("level", json())))
        {
            changes["preset"] = Text(fan, "preset");
            changes["level"]  = level;
        }

        if(!changes.empty())
        {
            changes["id"] = id;
            commands.push_back({ { "cmd", "set" }, { "fan", changes } });
        }
    }

    return(commands);
}
