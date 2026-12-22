/*---------------------------------------------------------*\
| TrapShackFanProfile.h                                     |
|                                                           |
|   The fans' part of a profile: what is kept from Fan      |
|   Control's status, and the commands that bring it back.  |
|   Fan control itself is never switched on or off by a     |
|   profile, and its safety limits stay with the engine.    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <vector>

#include <nlohmann/json.hpp>

namespace TrapShackFanProfile
{
    /* TrapShack runs the fans, by this status */
    bool                        Running(const nlohmann::json& status);

    /* The preset and each fan's own setting; null while TrapShack doesn't run them */
    nlohmann::json              Keep(const nlohmann::json& status);

    /* From how the fans are now to what was kept: only what differs, and only
       for fans that are here. Nothing while TrapShack doesn't run them */
    std::vector<nlohmann::json> Commands(const nlohmann::json& kept, const nlohmann::json& status);
}
