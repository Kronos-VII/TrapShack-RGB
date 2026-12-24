/*---------------------------------------------------------*\
| TrapShackFanBridge.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanBridge.h"
#include "LianLiWirelessDongle.h"
#include "TrapShackFanRegistry.h"
#include "LogManager.h"
#include "nlohmann/json.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include "TrapShackPipe.h"
#include "TrapShackUniHubFans.h"
#include "TrapShackLianLiCommandFans.h"
#endif

using json = nlohmann::json;

namespace TrapShackFanBridge
{

namespace
{
    /*-----------------------------------------------------*\
    | Lian Li wireless: one control for a device's fans,    |
    | one for an AIO's pump. Both live in one radio frame,  |
    | so the last wanted value of each is kept here.        |
    \*-----------------------------------------------------*/
    struct Wanted
    {
        unsigned int    fans        = 50;
        unsigned int    pump        = 100;
        bool            fans_driven = false;
        bool            pump_driven = false;
    };

    std::mutex                              wanted_mutex;
    std::map<LianLiWireless::Mac, Wanted>   wanted;

    /*-----------------------------------------------------*\
    | Driver fans (Corsair, UNI HUB): when each was last    |
    | asked for, so a silent engine never leaves one stuck  |
    \*-----------------------------------------------------*/
    std::mutex                                                      driven_mutex;
    std::map<std::string, std::chrono::steady_clock::time_point>    driven;
    const std::chrono::seconds                                      DRIVEN_TIMEOUT(10);

    json ListProviders()
    {
        json fans = json::array();

        TrapShackFanRegistry::ForEach([&](TrapShackFanProvider* provider)
        {
            for(const TrapShackFanChannel& channel : provider->FanChannels())
            {
                json fan = {
                    { "id",       channel.id },
                    { "name",     channel.name },
                    { "hardware", channel.hardware },
                    { "rpm",      channel.rpm },
                    { "percent",  channel.percent },
                    { "min",      channel.min_percent },
                    { "pump",     channel.pump },
                    { "vrm",      channel.vrm },
                    { "own_switch", channel.own_switch },
                };
                if(channel.liquid_celsius)
                {
                    fan["liquid"] = std::round(*channel.liquid_celsius * 10.0f) / 10.0f;
                }
                fans.push_back(fan);
            }
        });

        return(fans);
    }

    void DriveProvider(const std::string& id, bool release, unsigned int percent)
    {
        TrapShackFanRegistry::ForEach([&](TrapShackFanProvider* provider)
        {
            if(release)
            {
                provider->ReleaseFan(id);
            }
            else
            {
                provider->SetFanPercent(id, percent);
            }
        });

        std::lock_guard<std::mutex> lock(driven_mutex);

        if(release)
        {
            driven.erase(id);
        }
        else
        {
            driven[id] = std::chrono::steady_clock::now();
        }
    }

    std::string MacText(const LianLiWireless::Mac& mac)
    {
        char text[18];
        snprintf(text, sizeof(text), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        return(std::string(text));
    }

    bool ParseId(const std::string& id, LianLiWireless::Mac& mac, bool& pump)
    {
        const std::string prefix = "lianli:";

        if(id.compare(0, prefix.size(), prefix) != 0 || id.size() < prefix.size() + 12)
        {
            return(false);
        }

        for(size_t i = 0; i < 6; i++)
        {
            unsigned int byte = 0;
            if(sscanf(id.c_str() + prefix.size() + i * 2, "%2x", &byte) != 1)
            {
                return(false);
            }
            mac[i] = (uint8_t)byte;
        }

        /* A water block's pump, or a case's rear fan, rides on the second value */
        pump = id.size() > prefix.size() + 12
            && (id.compare(prefix.size() + 12, std::string::npos, ":pump") == 0 || id.compare(prefix.size() + 12, std::string::npos, ":rear") == 0);
        return(true);
    }

    unsigned int ToPercent(uint8_t pwm)
    {
        return((pwm * 100u + 127u) / 255u);
    }

    json ListLianLi()
    {
        json fans = json::array();
        std::shared_ptr<LianLiWireless::Dongle> dongle = LianLiWireless::Dongle::Existing();

        if(!dongle)
        {
            return(fans);
        }

        for(const LianLiWireless::DeviceInfo& info : dongle->GetFanDevices())
        {
            std::string  base     = "lianli:" + MacText(info.mac);
            unsigned int min      = LianLiWireless::MinDutyPercent(info);

            /*---------------------------------------------*\
            | Lancool 217 / V150: a front pair and a rear   |
            | fan, each its own control once fitted (type 1 |
            | in its slot); the V150 always offers front    |
            \*---------------------------------------------*/
            if(info.family == LianLiWireless::FAMILY_CASE)
            {
                bool v150   = (info.device_type == 66);
                bool front  = v150 || info.fan_types[0] == 1 || info.fan_types[1] == 1;
                bool rear   = info.fan_types[2] == 1;

                if(front)
                {
                    fans.push_back({
                        { "id",       base },
                        { "name",     info.name + " front fans" },
                        { "hardware", "Lian Li Wireless" },
                        { "rpm",      (int)(info.fan_types[0] == 1 ? info.fan_rpm[0] : info.fan_rpm[1]) },
                        { "percent",  (int)ToPercent(info.current_pwm[0]) },
                        { "min",      min },
                        { "pump",     false },
                    });
                }
                if(rear)
                {
                    fans.push_back({
                        { "id",       base + ":rear" },
                        { "name",     info.name + " rear fan" },
                        { "hardware", "Lian Li Wireless" },
                        { "rpm",      (int)info.fan_rpm[2] },
                        { "percent",  (int)ToPercent(info.current_pwm[2]) },
                        { "min",      min },
                        { "pump",     false },
                    });
                }
                continue;
            }
            bool         aio      = (info.family == LianLiWireless::FAMILY_AIO);
            unsigned int rpm_sum  = 0;
            unsigned int rpm_n    = 0;

            for(unsigned int slot = 0; slot < info.fan_count && slot < 4; slot++)
            {
                if(info.fan_rpm[slot] > 0)
                {
                    rpm_sum += info.fan_rpm[slot];
                    rpm_n++;
                }
            }

            if(info.fan_count > 0)
            {
                std::string name = info.name;

                if(info.fan_count > 1)
                {
                    name += " (" + std::to_string(info.fan_count) + " fans)";
                }

                fans.push_back({
                    { "id",       base },
                    { "name",     aio ? info.name + " fans" : name },
                    { "hardware", "Lian Li Wireless" },
                    { "rpm",      rpm_n ? (int)(rpm_sum / rpm_n) : 0 },
                    { "percent",  (int)ToPercent(info.current_pwm[0]) },
                    { "min",      min },
                    { "pump",     false },
                });
            }

            if(aio)
            {
                fans.push_back({
                    { "id",       base + ":pump" },
                    { "name",     info.name + " pump" },
                    { "hardware", "Lian Li Wireless" },
                    { "rpm",      (int)info.fan_rpm[3] },
                    { "percent",  (int)ToPercent(info.current_pwm[3]) },
                    { "min",      min },
                    { "pump",     true },
                });
            }
        }

        return(fans);
    }

    void DriveLianLi(const LianLiWireless::Mac& mac, bool pump, bool release, unsigned int percent, bool rear = false)
    {
        std::shared_ptr<LianLiWireless::Dongle> dongle = LianLiWireless::Dongle::Existing();

        if(!dongle)
        {
            return;
        }

        std::lock_guard<std::mutex> lock(wanted_mutex);
        bool                        fresh = (wanted.find(mac) == wanted.end());
        Wanted&                     w = wanted[mac];

        /*-------------------------------------------------*\
        | A case's other control starts at what the case    |
        | runs now, so driving the front never sends the    |
        | rear to full (and the reverse)                    |
        \*-------------------------------------------------*/
        if(fresh)
        {
            for(const LianLiWireless::DeviceInfo& info : dongle->GetFanDevices())
            {
                if(info.mac == mac && info.family == LianLiWireless::FAMILY_CASE)
                {
                    w.fans = ToPercent(info.current_pwm[0]);
                    w.pump = ToPercent(info.current_pwm[2]);
                }
            }
        }

        if(pump)
        {
            w.pump_driven = !release;
            /* A released pump runs safe at full; a released case rear fan keeps its speed */
            w.pump        = release ? (rear ? w.pump : 100) : percent;
        }
        else
        {
            w.fans_driven = !release;
            w.fans        = percent;
        }

        if(!w.fans_driven && !w.pump_driven)
        {
            dongle->ReleaseFans(mac);
            wanted.erase(mac);
            return;
        }

        /*-------------------------------------------------*\
        | Fans handed back while the pump is still driven   |
        | keep their last speed (and the reverse)           |
        \*-------------------------------------------------*/
        dongle->SetFanSpeed(mac, w.fans, w.pump);
    }
}

std::string Handle(const std::string& request)
{
    json command = json::parse(request, nullptr, false);

    if(!command.is_object())
    {
        return("{\"ok\":false,\"error\":\"bad request\"}");
    }

    std::string cmd = command.value("cmd", std::string());

    if(cmd == "list")
    {
        json reply;
        reply["ok"]   = true;
        reply["fans"] = ListLianLi();

        for(const json& fan : ListProviders())
        {
            reply["fans"].push_back(fan);
        }
        return(reply.dump());
    }

    if(cmd == "set" || cmd == "release")
    {
        std::string         id      = command.value("id", std::string());
        int                 percent = command.value("percent", 100);
        LianLiWireless::Mac mac;
        bool                pump    = false;

        percent = (percent < 0) ? 0 : ((percent > 100) ? 100 : percent);

        if(ParseId(id, mac, pump))
        {
            bool rear = id.size() > 5 && id.compare(id.size() - 5, 5, ":rear") == 0;
            DriveLianLi(mac, pump, cmd == "release", (unsigned int)percent, rear);
            return("{\"ok\":true}");
        }

        if(id.find(':') == std::string::npos)
        {
            return("{\"ok\":false,\"error\":\"unknown fan\"}");
        }

        DriveProvider(id, cmd == "release", (unsigned int)percent);
        return("{\"ok\":true}");
    }

    return("{\"ok\":false,\"error\":\"unknown command\"}");
}

void Housekeeping()
{
    std::vector<std::string>              stale;
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    {
        std::lock_guard<std::mutex> lock(driven_mutex);

        for(const std::pair<const std::string, std::chrono::steady_clock::time_point>& entry : driven)
        {
            if(now - entry.second > DRIVEN_TIMEOUT)
            {
                stale.push_back(entry.first);
            }
        }
    }

    for(const std::string& id : stale)
    {
        LOG_WARNING("[TrapShack Fans] Fan Control went quiet, handing %s back", id.c_str());
        DriveProvider(id, true, 0);
    }
}

/*---------------------------------------------------------*\
| Pipe server (Windows)                                     |
\*---------------------------------------------------------*/
#ifdef _WIN32
namespace
{
    const wchar_t* const    PIPE_NAME   = L"\\\\.\\pipe\\TrapShackFanBridge";
    const size_t            LONGEST_REQUEST = 64 * 1024;
    HANDLE                  stop_event  = NULL;
    std::thread*            server      = nullptr;
    std::thread*            keeper      = nullptr;

    /*-----------------------------------------------------*\
    | Every 2 s: hand back silent fans. Every 30 s: look    |
    | for UNI HUBs plugged in or out. Sleeps otherwise.     |
    \*-----------------------------------------------------*/
    void Keep()
    {
        unsigned int ticks = 0;

        TrapShackUniHub::Rescan();
        TrapShackLianLiCommand::Rescan();

        while(WaitForSingleObject(stop_event, 2000) == WAIT_TIMEOUT)
        {
            Housekeeping();

            if(++ticks % 15 == 0)
            {
                TrapShackUniHub::Rescan();
                TrapShackLianLiCommand::Rescan();
            }
        }
    }

    void Serve()
    {
        /* SYSTEM and administrators only */
        TrapShackPipe::Serve({ PIPE_NAME, L"D:P(A;;GA;;;SY)(A;;GA;;;BA)", LONGEST_REQUEST, Handle }, stop_event);
    }
}

void Start()
{
    if(server != nullptr)
    {
        return;
    }

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    server     = new std::thread(Serve);
    keeper     = new std::thread(Keep);
}

void Stop()
{
    if(server == nullptr)
    {
        return;
    }

    SetEvent(stop_event);
    server->join();
    keeper->join();
    delete server;
    delete keeper;
    server = nullptr;
    keeper = nullptr;
    CloseHandle(stop_event);
    stop_event = NULL;

    /*-----------------------------------------------------*\
    | Wired hubs back to motherboard PWM                    |
    \*-----------------------------------------------------*/
    TrapShackUniHub::CloseAll();
    TrapShackLianLiCommand::CloseAll();
}
#else
void Start() {}
void Stop()  {}
#endif

}
