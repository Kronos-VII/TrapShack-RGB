/*---------------------------------------------------------*\
| LianLiWirelessManager.cpp                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstdio>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include "nlohmann/json.hpp"
#include "DetectionManager.h"
#include "LianLiWirelessDongle.h"
#include "LianLiWirelessManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "RGBController_LianLiWireless.h"
#include "SettingsManager.h"

using json = nlohmann::json;

namespace LianLiWireless
{
namespace Manager
{

namespace
{
    /*-----------------------------------------------------*\
    | Setup (detection and the watcher) is serialised       |
    \*-----------------------------------------------------*/
    std::mutex                  setup_mutex;

    /*-----------------------------------------------------*\
    | The dongle stays open for the life of the process so  |
    | devices that appear later are still noticed even when |
    | none were found at startup. Intentionally never freed: |
    | the process exit closes the USB handles.              |
    \*-----------------------------------------------------*/
    std::shared_ptr<Dongle>*    keepalive       = new std::shared_ptr<Dongle>();

    std::mutex                  watcher_mutex;
    std::condition_variable     watcher_cv;
    bool                        watcher_running = false;

    std::mutex                  command_mutex;
    long long                   last_command_id = 0;
    bool                        settings_hooked = false;

    std::mutex                  publish_mutex;
    std::string                 last_published;

    const std::chrono::seconds  WATCH_INTERVAL(15);

    std::string ControllerLocation(const Mac& mac)
    {
        return("Lian Li Wireless: " + MacToString(mac));
    }

    bool ParseMac(const std::string& text, Mac& mac)
    {
        unsigned int b[6];
        if(sscanf(text.c_str(), "%2x:%2x:%2x:%2x:%2x:%2x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6)
        {
            return(false);
        }
        for(int i = 0; i < 6; i++)
        {
            mac[i] = (uint8_t)b[i];
        }
        return(true);
    }

    std::shared_ptr<Dongle> CurrentDongle()
    {
        std::lock_guard<std::mutex> lock(setup_mutex);
        return(*keepalive);
    }

    /*-----------------------------------------------------*\
    | Publish the state for the app. Written only when it   |
    | changes; never saved to disk by us.                   |
    \*-----------------------------------------------------*/
    void PublishState()
    {
        std::shared_ptr<Dongle> dongle = CurrentDongle();

        json state;
        state["receiver"] = (dongle != nullptr);
        state["status"]   = GetStatusMessage();
        state["devices"]  = json::array();

        if(dongle)
        {
            Dongle::Snapshot snap = dongle->GetSnapshot();

            state["busy"]               = snap.busy;
            state["result"]["id"]       = snap.result_id;
            state["result"]["ok"]       = snap.result_ok;
            state["result"]["message"]  = snap.result_message;

            for(const Dongle::Nearby& n : snap.nearby)
            {
                json d;
                d["mac"]  = MacToString(n.info.mac);
                d["name"] = n.info.name;
                d["leds"] = n.info.total_leds;
                d["fans"] = n.info.fan_count;
                d["state"] = (n.state == Dongle::PAIR_STATE_PAIRED)    ? "paired"
                           : (n.state == Dongle::PAIR_STATE_AVAILABLE) ? "available"
                           :                                             "other";
                state["devices"].push_back(d);
            }
        }

        std::string dump = state.dump();
        {
            std::lock_guard<std::mutex> lock(publish_mutex);
            if(dump == last_published)
            {
                return;
            }
            last_published = dump;
        }

        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings != nullptr)
        {
            settings->SetSettings(STATE_KEY, state);
        }
    }

    /*-----------------------------------------------------*\
    | Device list changes                                   |
    \*-----------------------------------------------------*/
    bool ControllerExists(const std::string& location)
    {
        DetectionManager* dm    = DetectionManager::get();
        bool              found = false;

        dm->LockRGBControllers();
        for(RGBController* controller : dm->GetRGBControllers())
        {
            if(controller->GetLocation() == location)
            {
                found = true;
                break;
            }
        }
        dm->UnlockRGBControllers();

        return(found);
    }

    void AddLateDevice(const DeviceInfo& info)
    {
        std::shared_ptr<Dongle> dongle = CurrentDongle();

        if(!dongle || ControllerExists(ControllerLocation(info.mac)))
        {
            return;
        }

        /*-------------------------------------------------*\
        | Registering loads the active profile for the new  |
        | device, so it lights up like everything else      |
        \*-------------------------------------------------*/
        DetectionManager::get()->RegisterRGBController(new RGBController_LianLiWireless(dongle, info));
    }

    void RemoveDevice(const Mac& mac)
    {
        DetectionManager* dm       = DetectionManager::get();
        std::string       location = ControllerLocation(mac);
        RGBController*    victim   = nullptr;

        dm->LockRGBControllers();
        for(RGBController* controller : dm->GetRGBControllers())
        {
            if(controller->GetLocation() == location)
            {
                victim = controller;
                break;
            }
        }
        dm->UnlockRGBControllers();

        if(victim != nullptr)
        {
            dm->UnregisterRGBController(victim);
            delete victim;
        }
    }

    void HookDongle(std::shared_ptr<Dongle> dongle)
    {
        dongle->SetCallbacks(AddLateDevice, RemoveDevice, PublishState);
    }

    /*-----------------------------------------------------*\
    | Requests from the app                                 |
    \*-----------------------------------------------------*/
    void HandleCommand(const json& cmd)
    {
        if(!cmd.is_object() || !cmd.contains("id") || !cmd["id"].is_number())
        {
            return;
        }

        long long id = cmd["id"].get<long long>();
        {
            std::lock_guard<std::mutex> lock(command_mutex);
            if(id <= last_command_id)
            {
                return;
            }
            last_command_id = id;
        }

        std::string action = cmd.value("action", "");
        std::shared_ptr<Dongle> dongle = CurrentDongle();

        if(!dongle)
        {
            return;
        }

        if(action == "watch")
        {
            dongle->WatchClosely(90);
        }
        else if(action == "pair" || action == "unpair")
        {
            Mac mac;
            if(ParseMac(cmd.value("mac", ""), mac))
            {
                dongle->WatchClosely(90);
                /*-----------------------------------------*\
                | No PublishState here: we are inside a     |
                | settings callback, and writing settings   |
                | from one would deadlock. The worker       |
                | publishes the result when it is done.     |
                \*-----------------------------------------*/
                dongle->QueueCommand((int)(id & 0x7FFFFFFF), action == "pair", mac);
            }
        }
    }

    void SettingsChanged(void* /*arg*/, unsigned int reason)
    {
        if(reason != SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED)
        {
            return;
        }

        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings != nullptr)
        {
            HandleCommand(settings->GetSettings(COMMAND_KEY));
        }
    }

    void HookSettings()
    {
        std::lock_guard<std::mutex> lock(command_mutex);

        if(settings_hooked)
        {
            return;
        }

        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings == nullptr)
        {
            return;
        }

        /*-------------------------------------------------*\
        | Never replay a request left over from last time   |
        \*-------------------------------------------------*/
        json previous = settings->GetSettings(COMMAND_KEY);
        if(previous.is_object() && previous.contains("id") && previous["id"].is_number())
        {
            last_command_id = previous["id"].get<long long>();
        }

        settings->RegisterSettingsManagerCallback(SettingsChanged, nullptr);
        settings_hooked = true;
    }

    /*-----------------------------------------------------*\
    | Open the dongle and scan. Caller holds setup_mutex.   |
    \*-----------------------------------------------------*/
    std::shared_ptr<Dongle> OpenAndScan(std::vector<DeviceInfo>& devices)
    {
        std::shared_ptr<Dongle> dongle = Dongle::Acquire();

        if(!dongle)
        {
            return(nullptr);
        }

        *keepalive = dongle;
        HookDongle(dongle);

        dongle->BeginDetection();
        devices = dongle->DiscoverBoundDevices(3000);
        dongle->EndDetection(devices);

        return(dongle);
    }

    /*-----------------------------------------------------*\
    | Watcher: when the dongles are missing or locked by    |
    | L-Connect 3, look again every 15 seconds. It stops as |
    | soon as they are found, so it costs nothing after.    |
    \*-----------------------------------------------------*/
    void WatcherThread()
    {
        while(true)
        {
            {
                std::unique_lock<std::mutex> lock(watcher_mutex);
                watcher_cv.wait_for(lock, WATCH_INTERVAL);
            }

            std::vector<DeviceInfo>  devices;
            std::shared_ptr<Dongle>  dongle;

            {
                std::lock_guard<std::mutex> lock(setup_mutex);

                if(*keepalive)
                {
                    break;
                }

                dongle = OpenAndScan(devices);
            }

            if(dongle)
            {
                LOG_INFO("[Lian Li Wireless] Receiver became available, adding %u device(s)", (unsigned int)devices.size());

                for(const DeviceInfo& info : devices)
                {
                    AddLateDevice(info);
                }

                PublishState();
                break;
            }

            PublishState();
        }

        std::lock_guard<std::mutex> lock(watcher_mutex);
        watcher_running = false;
    }

    void StartWatcher()
    {
        std::lock_guard<std::mutex> lock(watcher_mutex);

        if(watcher_running)
        {
            return;
        }

        watcher_running = true;
        std::thread(WatcherThread).detach();
    }
}

std::vector<RGBController*> Detect()
{
    std::vector<RGBController*> detected;
    std::vector<DeviceInfo>     devices;
    std::shared_ptr<Dongle>     dongle;

    HookSettings();

    {
        std::lock_guard<std::mutex> lock(setup_mutex);
        dongle = OpenAndScan(devices);
    }

    if(!dongle)
    {
        StartWatcher();
        PublishState();
        return(detected);
    }

    for(const DeviceInfo& info : devices)
    {
        detected.push_back(new RGBController_LianLiWireless(dongle, info));
    }

    PublishState();
    return(detected);
}

}
}
