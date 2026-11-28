/*---------------------------------------------------------*\
| WLEDController.h                                          |
|                                                           |
|   WLED (https://kno.wled.ge) light strips and panels on   |
|   your network:                                           |
|     - found automatically with mDNS (_wled._tcp)          |
|     - effects use WLED's own built-in effects through its |
|       JSON API, so they run on the controller and cost    |
|       the PC nothing                                      |
|     - Direct (per-LED) mode streams over DDP, with a      |
|       keep-alive so WLED stays in live mode               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>
#include "nlohmann/json.hpp"

struct WLEDInfo
{
    std::string                 ip;
    std::string                 name;
    std::string                 mac;
    std::string                 version;
    unsigned int                led_count   = 0;
    std::vector<std::string>    effects;
    std::vector<int>            segments;
};

namespace WLED
{
    static const char* const SETTINGS_KEY = "WLEDDevices";

    /*-----------------------------------------------------*\
    | IPv4 addresses of WLED devices answering mDNS         |
    \*-----------------------------------------------------*/
    std::vector<std::string>    Discover(unsigned int timeout_ms);

    /*-----------------------------------------------------*\
    | Read /json (info, state and effect list)              |
    \*-----------------------------------------------------*/
    bool                        Query(const std::string& ip, WLEDInfo& info);

    /*-----------------------------------------------------*\
    | POST /json/state                                      |
    \*-----------------------------------------------------*/
    bool                        PostState(const std::string& ip, const nlohmann::json& state);

    /*-----------------------------------------------------*\
    | Index of the first effect matching one of the names,  |
    | or -1                                                 |
    \*-----------------------------------------------------*/
    int                         FindEffect(const WLEDInfo& info, const std::vector<std::string>& names);
}
