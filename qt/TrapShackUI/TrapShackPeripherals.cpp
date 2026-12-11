/*---------------------------------------------------------*\
| TrapShackPeripherals.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPeripherals.h"
#include "TrapShackPeripheralList.h"

#include <algorithm>
#include <iterator>
#include <mutex>
#include <set>

#include "nlohmann/json.hpp"
#include "ResourceManager.h"
#include "SettingsManager.h"

using json = nlohmann::json;

namespace TrapShackPeripherals
{

namespace
{
    const char* const   ON_KEY          = "TrapShackPeripherals";       /* { "on": [...] } */
    const char* const   FOUND_KEY       = "TrapShackPeripheralsFound";  /* { "found": [...] } */
    const char* const   DETECTORS_KEY   = "Detectors";

    /*-----------------------------------------------------*\
    | Keyboards added by hand, under their owner's name     |
    \*-----------------------------------------------------*/
    const char* const   BY_HAND_KEYS[]  = { "QMKTrapShackRGBDevices", "QMKVialRGBDevices" };

    SettingsManager* Settings()
    {
        return(ResourceManager::get()->GetSettingsManager());
    }

    std::set<std::string> Names(const char* key, const char* list)
    {
        const json              settings = Settings()->GetSettings(key);
        std::set<std::string>   names;

        if(settings.is_object() && settings.contains(list) && settings[list].is_array())
        {
            for(const json& name : settings[list])
            {
                if(name.is_string())
                {
                    names.insert(name.get<std::string>());
                }
            }
        }
        return(names);
    }

    std::set<std::string> ByHand()
    {
        std::set<std::string> names;

        for(const char* key : BY_HAND_KEYS)
        {
            const json settings = Settings()->GetSettings(key);

            if(settings.is_object() && settings.contains("devices") && settings["devices"].is_array())
            {
                for(const json& device : settings["devices"])
                {
                    if(device.is_object() && device.contains("name") && device["name"].is_string())
                    {
                        names.insert(device["name"].get<std::string>());
                    }
                }
            }
        }
        return(names);
    }

    bool IsPeripheral(const std::string& detector)
    {
        const Detector* known = std::lower_bound(std::begin(DETECTORS), std::end(DETECTORS), detector, [](const Detector& entry, const std::string& name)
        {
            return(name.compare(entry.name) > 0);
        });

        return((known != std::end(DETECTORS) && detector == known->name) || ByHand().count(detector) > 0);
    }
}

bool IsOff(const std::string& detector)
{
    return(IsPeripheral(detector) && Names(ON_KEY, "on").count(detector) == 0);
}

void Found(const std::string& detector)
{
    static std::mutex               mutex;
    static std::set<std::string>    found;      /* since this program started */

    std::lock_guard<std::mutex> lock(mutex);

    if(found.insert(detector).second)
    {
        Settings()->SetSettings(FOUND_KEY, { { "found", found } });
    }
}

std::vector<Entry> List()
{
    const std::set<std::string> on      = Names(ON_KEY, "on");
    const std::set<std::string> found   = Names(FOUND_KEY, "found");
    std::vector<Entry>          entries;

    auto add = [&](const std::string& name, const char* kind)
    {
        entries.push_back({ name, kind, on.count(name) > 0, found.count(name) > 0 });
    };

    for(const Detector& detector : DETECTORS)
    {
        add(detector.name, detector.kind);
    }
    for(const std::string& name : ByHand())
    {
        add(name, "keyboard");
    }
    return(entries);
}

void Set(const std::string& detector, bool turn_on)
{
    std::set<std::string> on = Names(ON_KEY, "on");

    if(turn_on)
    {
        on.insert(detector);

        /*-------------------------------------------------*\
        | It may also have been switched off in the list of |
        | supported devices, which would win                |
        \*-------------------------------------------------*/
        json detectors = Settings()->GetSettings(DETECTORS_KEY);

        if(detectors.is_object() && detectors.contains("detectors") && detectors["detectors"].contains(detector))
        {
            detectors["detectors"][detector] = true;
            Settings()->SetSettings(DETECTORS_KEY, detectors);
        }
    }
    else
    {
        on.erase(detector);
    }

    Settings()->SetSettings(ON_KEY, { { "on", on } });
    Settings()->SaveSettings();
}

}
