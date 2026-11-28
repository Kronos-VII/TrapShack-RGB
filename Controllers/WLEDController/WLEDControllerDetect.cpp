/*---------------------------------------------------------*\
| WLEDControllerDetect.cpp                                  |
|                                                           |
|   Finds WLED devices on the network automatically, plus   |
|   any added by address under the "WLEDDevices" setting.   |
|   Devices already set up as plain DDP devices are left    |
|   to that driver so nothing is controlled twice.          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <set>
#include "DetectionManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "RGBController_WLED.h"
#include "SettingsManager.h"
#include "WLEDController.h"

using json = nlohmann::json;

DetectedControllers DetectWLEDControllers()
{
    DetectedControllers     detected;
    std::set<std::string>   candidates;
    std::set<std::string>   skip;
    std::set<std::string>   seen_macs;
    SettingsManager*        settings = ResourceManager::get()->GetSettingsManager();

    json wled_settings = settings->GetSettings(WLED::SETTINGS_KEY);
    json ddp_settings  = settings->GetSettings("DDPDevices");

    if(ddp_settings.contains("devices") && ddp_settings["devices"].is_array())
    {
        for(const json& dev : ddp_settings["devices"])
        {
            if(dev.contains("ip") && dev["ip"].is_string())
            {
                skip.insert(dev["ip"].get<std::string>());
            }
        }
    }

    bool auto_discover = !wled_settings.is_object() || wled_settings.value("auto_discover", true);

    if(auto_discover)
    {
        for(const std::string& ip : WLED::Discover(1500))
        {
            candidates.insert(ip);
        }
    }

    if(wled_settings.is_object() && wled_settings.contains("devices") && wled_settings["devices"].is_array())
    {
        for(const json& dev : wled_settings["devices"])
        {
            if(dev.contains("ip") && dev["ip"].is_string() && !dev["ip"].get<std::string>().empty())
            {
                candidates.insert(dev["ip"].get<std::string>());
            }
        }
    }

    for(const std::string& ip : candidates)
    {
        if(skip.count(ip) > 0)
        {
            continue;
        }

        WLEDInfo info;
        if(!WLED::Query(ip, info))
        {
            LOG_INFO("[WLED] %s did not answer", ip.c_str());
            continue;
        }

        /*-------------------------------------------------*\
        | A device with two addresses is added once         |
        \*-------------------------------------------------*/
        if(!info.mac.empty() && !seen_macs.insert(info.mac).second)
        {
            continue;
        }

        LOG_INFO("[WLED] Found %s at %s (%u LEDs)", info.name.c_str(), ip.c_str(), info.led_count);
        detected.push_back(new RGBController_WLED(info));
    }

    return(detected);
}

REGISTER_DETECTOR("WLED", DetectWLEDControllers);
