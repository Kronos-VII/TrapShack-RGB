/*---------------------------------------------------------*\
| TrapShackReliability.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include "nlohmann/json.hpp"
#include "DetectionManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "TrapShackLighting.h"
#include "TrapShackReliability.h"

using json  = nlohmann::json;

/*---------------------------------------------------------*\
| Safety                                                    |
\*---------------------------------------------------------*/
namespace TrapShackSafety
{

namespace
{
    const auto              LOOK_EVERY      = std::chrono::seconds(5);
    const int               FREEZE_LOOKS    = 18;   /* 90 s. Counted, not timed: a PC asleep in the middle of a scan is no freeze */
    const int               CRASH_STRIKES   = 2;

    std::mutex              safety_mutex;
    filesystem::path        crumb_path;
    bool                    exit_on_hang    = false;
    bool                    initialised     = false;

    std::map<std::string, std::string>  quarantined;    /* name -> reason */
    std::map<std::string, int>          strikes;

    std::string             active_stage;
    int                     active_looks    = 0;    /* how often the watchdog has seen it at work */

    SettingsManager* Settings()
    {
        return(ResourceManager::get()->GetSettingsManager());
    }

    /*-----------------------------------------------------*\
    | Caller holds safety_mutex                             |
    \*-----------------------------------------------------*/
    json ToJson()
    {
        json j;
        j["quarantined"] = json::object();
        j["strikes"]     = json::object();
        for(const std::pair<const std::string, std::string>& q : quarantined)
        {
            j["quarantined"][q.first] = q.second;
        }
        for(const std::pair<const std::string, int>& s : strikes)
        {
            j["strikes"][s.first] = s.second;
        }
        return(j);
    }

    void FromJson(const json& j)
    {
        quarantined.clear();
        strikes.clear();

        if(!j.is_object())
        {
            return;
        }

        if(j.contains("quarantined") && j["quarantined"].is_object())
        {
            for(json::const_iterator it = j["quarantined"].begin(); it != j["quarantined"].end(); ++it)
            {
                if(it.value().is_string())
                {
                    quarantined[it.key()] = it.value().get<std::string>();
                }
            }
        }

        if(j.contains("strikes") && j["strikes"].is_object())
        {
            for(json::const_iterator it = j["strikes"].begin(); it != j["strikes"].end(); ++it)
            {
                if(it.value().is_number_integer())
                {
                    strikes[it.key()] = it.value().get<int>();
                }
            }
        }
    }

    /*-----------------------------------------------------*\
    | Persist. Never called from a settings callback.       |
    \*-----------------------------------------------------*/
    void Save(const json& state)
    {
        SettingsManager* settings = Settings();
        if(settings != nullptr)
        {
            settings->SetSettings(SETTINGS_KEY, state);
            settings->SaveSettings();
        }
    }

    void WriteCrumb(const std::string& stage)
    {
        if(crumb_path.empty())
        {
            return;
        }

        /*-------------------------------------------------*\
        | A plain write is enough: if the process dies the  |
        | OS still has the data                             |
        \*-------------------------------------------------*/
        std::ofstream out(crumb_path, std::ios::binary | std::ios::trunc);
        out << stage;
    }

    void RemoveCrumb()
    {
        if(!crumb_path.empty())
        {
            std::error_code ec;
            filesystem::remove(crumb_path, ec);
        }
    }

    /*-----------------------------------------------------*\
    | The app clears entries ("Try again"): pick that up    |
    | Runs inside a settings callback: read only.           |
    \*-----------------------------------------------------*/
    void SettingsChanged(void*, unsigned int reason)
    {
        if(reason != SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED || ResourceManager::get()->IsLocalClient())
        {
            return;
        }

        json state = Settings()->GetSettings(SETTINGS_KEY);

        std::lock_guard<std::mutex> lock(safety_mutex);
        FromJson(state);
    }

    void WatchdogThread()
    {
        while(true)
        {
            std::this_thread::sleep_for(LOOK_EVERY);

            std::string frozen;
            json        state;
            {
                std::lock_guard<std::mutex> lock(safety_mutex);

                if(active_stage.empty() || ++active_looks < FREEZE_LOOKS)
                {
                    continue;
                }

                frozen                = active_stage;
                quarantined[frozen]   = "froze";
                active_stage.clear();
                state                 = ToJson();
            }

            LOG_ERROR("[TrapShack Safety] Detector \"%s\" stopped responding; it will be skipped from now on", frozen.c_str());
            Save(state);

            if(exit_on_hang)
            {
                /*-----------------------------------------*\
                | The service cannot get its thread back.   |
                | Exit so Windows restarts it (recovery     |
                | actions are set at install), and the next |
                | start skips the frozen detector.          |
                \*-----------------------------------------*/
                std::error_code ec;
                filesystem::remove(crumb_path, ec);
                std::_Exit(3);
            }
        }
    }
}

void Init(const filesystem::path& config_dir, bool exit_on_freeze)
{
    std::string crashed;

    {
        std::lock_guard<std::mutex> lock(safety_mutex);
        if(initialised)
        {
            return;
        }
        initialised  = true;
        exit_on_hang = exit_on_freeze;
        crumb_path   = config_dir / "detection.crumb";
    }

    SettingsManager* settings = Settings();
    json             state    = (settings != nullptr) ? settings->GetSettings(SETTINGS_KEY) : json();

    /*-----------------------------------------------------*\
    | A crumb left behind means the last run died inside    |
    | that detector                                         |
    \*-----------------------------------------------------*/
    {
        std::ifstream in(crumb_path, std::ios::binary);
        if(in)
        {
            std::getline(in, crashed);
        }
    }
    {
        std::error_code ec;
        filesystem::remove(crumb_path, ec);
    }

    json save;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(safety_mutex);
        FromJson(state);

        if(!crashed.empty() && quarantined.count(crashed) == 0)
        {
            int count = ++strikes[crashed];
            changed   = true;

            LOG_WARNING("[TrapShack Safety] Last run stopped while detecting \"%s\" (%d of %d)", crashed.c_str(), count, CRASH_STRIKES);

            if(count >= CRASH_STRIKES)
            {
                quarantined[crashed] = "crashed";
                strikes.erase(crashed);
                LOG_ERROR("[TrapShack Safety] Skipping \"%s\" from now on", crashed.c_str());
            }
        }

        for(const std::pair<const std::string, std::string>& q : quarantined)
        {
            LOG_WARNING("[TrapShack Safety] \"%s\" is skipped (%s last time)", q.first.c_str(), q.second.c_str());
        }

        save = ToJson();
    }

    if(changed)
    {
        Save(save);
    }

    if(settings != nullptr)
    {
        settings->RegisterSettingsManagerCallback(SettingsChanged, nullptr);
    }

    std::thread(WatchdogThread).detach();
}

bool IsQuarantined(const std::string& detector)
{
    std::lock_guard<std::mutex> lock(safety_mutex);
    return(quarantined.count(detector) > 0);
}

void BeginDetector(const std::string& detector)
{
    std::lock_guard<std::mutex> lock(safety_mutex);
    active_stage = detector;
    active_looks = 0;
    WriteCrumb(detector);
}

void EndDetector()
{
    json save;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(safety_mutex);

        /*-------------------------------------------------*\
        | A detector that got through cleanly is forgiven   |
        \*-------------------------------------------------*/
        if(strikes.erase(active_stage) > 0)
        {
            changed = true;
            save    = ToJson();
        }
        active_stage.clear();

        /* Devices plugged in later are detected outside a scan: nothing else clears it then */
        RemoveCrumb();
    }

    if(changed)
    {
        Save(save);
    }
}

void DetectionFinished()
{
    std::lock_guard<std::mutex> lock(safety_mutex);
    active_stage.clear();
    RemoveCrumb();
}

}

/*---------------------------------------------------------*\
| Boot retry                                                |
\*---------------------------------------------------------*/
namespace TrapShackBootRetry
{

namespace
{
    const char* const   SMBUS_KEY       = "SMBus (motherboard and RAM lighting)";
    const int           FORGET_AFTER    = 3;    /* boots missing in a row */
    const int           RETRY_DELAYS[]  = { 20, 40 };   /* seconds: ~20 s and ~60 s after the first scan */

    std::mutex          retry_mutex;
    bool                started         = false;
    bool                boot_phase      = true;
    int                 attempts        = 0;
    bool                retry_pending   = false;

    std::set<std::string> PresentKeys()
    {
        std::set<std::string> keys;
        DetectionManager*     dm = DetectionManager::get();
        bool                  any_i2c = false;

        dm->LockRGBControllers();
        for(RGBController* controller : dm->GetRGBControllers())
        {
            if(!(controller->GetFlags() & CONTROLLER_FLAG_LOCAL))
            {
                continue;
            }

            std::string location = controller->GetLocation();
            if(location.rfind("I2C", 0) == 0)
            {
                any_i2c = true;
            }

            if(!SelfHealing(location))
            {
                keys.insert(TrapShackLighting::ControllerKey(controller));
            }
        }
        dm->UnlockRGBControllers();

        if(any_i2c && !dm->GetI2CInterfaceFailed())
        {
            keys.insert(SMBUS_KEY);
        }

        return(keys);
    }

    void ScheduleRescan(int delay_seconds)
    {
        std::thread([delay_seconds]()
        {
            std::this_thread::sleep_for(std::chrono::seconds(delay_seconds));
            LOG_INFO("[TrapShack Boot] Looking again for devices that were not ready at startup");
            ResourceManager::get()->RescanDevices();
        }).detach();
    }

    /*-----------------------------------------------------*\
    | Runs on the detection thread when a scan completes    |
    \*-----------------------------------------------------*/
    void DetectionChanged(void*, unsigned int reason)
    {
        if(reason != DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE)
        {
            return;
        }

        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings == nullptr)
        {
            return;
        }

        std::set<std::string> present = PresentKeys();
        json                  stored  = settings->GetSettings(SETTINGS_KEY);
        std::map<std::string, int> expected;

        if(stored.is_object() && stored.contains("expected") && stored["expected"].is_object())
        {
            for(json::const_iterator it = stored["expected"].begin(); it != stored["expected"].end(); ++it)
            {
                if(it.value().is_number_integer())
                {
                    expected[it.key()] = it.value().get<int>();
                }
            }
        }

        std::vector<std::string> missing;
        for(const std::pair<const std::string, int>& e : expected)
        {
            if(present.count(e.first) == 0)
            {
                missing.push_back(e.first);
            }
        }

        {
            std::lock_guard<std::mutex> lock(retry_mutex);

            retry_pending = false;

            /*---------------------------------------------*\
            | Right after startup: wait for late devices    |
            \*---------------------------------------------*/
            if(boot_phase && !missing.empty() && attempts < (int)(sizeof(RETRY_DELAYS) / sizeof(RETRY_DELAYS[0])))
            {
                int delay = RETRY_DELAYS[attempts];
                attempts++;
                retry_pending = true;

                LOG_INFO("[TrapShack Boot] %u expected device(s) not found yet (first: %s); retrying in %d s",
                         (unsigned int)missing.size(), missing[0].c_str(), delay);

                ScheduleRescan(delay);
                return;
            }

            boot_phase = false;
        }

        /*-------------------------------------------------*\
        | Settle the list: found devices are expected next  |
        | time; ones missing for several boots are dropped  |
        \*-------------------------------------------------*/
        std::map<std::string, int> next;
        for(const std::string& key : present)
        {
            next[key] = 0;
        }
        for(const std::string& key : missing)
        {
            int misses = expected[key] + 1;
            if(misses < FORGET_AFTER)
            {
                next[key] = misses;
            }
        }

        if(next != expected)
        {
            json out;
            out["expected"] = json::object();
            for(const std::pair<const std::string, int>& e : next)
            {
                out["expected"][e.first] = e.second;
            }
            settings->SetSettings(SETTINGS_KEY, out);
            settings->SaveSettings();
        }
    }
}

bool SelfHealing(const std::string& location)
{
    return(location.rfind("HID:", 0) == 0 || location.rfind("Lian Li Wireless", 0) == 0);
}

void Start()
{
    {
        std::lock_guard<std::mutex> lock(retry_mutex);
        if(started)
        {
            return;
        }
        started = true;
    }

    DetectionManager::get()->RegisterDetectionCallback(DetectionChanged, nullptr);
}

}
