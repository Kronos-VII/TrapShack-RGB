/*---------------------------------------------------------*\
| TrapShackFanBridge.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanBridge.h"
#include "LianLiWirelessDongle.h"
#include "LogManager.h"
#include "nlohmann/json.hpp"

#include <atomic>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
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

        pump = id.size() > prefix.size() + 12 && id.compare(prefix.size() + 12, std::string::npos, ":pump") == 0;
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

    void DriveLianLi(const LianLiWireless::Mac& mac, bool pump, bool release, unsigned int percent)
    {
        std::shared_ptr<LianLiWireless::Dongle> dongle = LianLiWireless::Dongle::Existing();

        if(!dongle)
        {
            return;
        }

        std::lock_guard<std::mutex> lock(wanted_mutex);
        Wanted&                     w = wanted[mac];

        if(pump)
        {
            w.pump_driven = !release;
            w.pump        = release ? 100 : percent;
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
        return(reply.dump());
    }

    if(cmd == "set" || cmd == "release")
    {
        std::string         id      = command.value("id", std::string());
        int                 percent = command.value("percent", 100);
        LianLiWireless::Mac mac;
        bool                pump    = false;

        if(!ParseId(id, mac, pump))
        {
            return("{\"ok\":false,\"error\":\"unknown fan\"}");
        }

        percent = (percent < 0) ? 0 : ((percent > 100) ? 100 : percent);
        DriveLianLi(mac, pump, cmd == "release", (unsigned int)percent);
        return("{\"ok\":true}");
    }

    return("{\"ok\":false,\"error\":\"unknown command\"}");
}

/*---------------------------------------------------------*\
| Pipe server (Windows)                                     |
\*---------------------------------------------------------*/
#ifdef _WIN32
namespace
{
    const wchar_t* const    PIPE_NAME   = L"\\\\.\\pipe\\TrapShackFanBridge";
    std::atomic<bool>       stopping(false);
    std::thread*            server      = nullptr;

    void Serve()
    {
        /*-------------------------------------------------*\
        | SYSTEM and administrators only                    |
        \*-------------------------------------------------*/
        SECURITY_ATTRIBUTES  attributes;
        PSECURITY_DESCRIPTOR security = NULL;

        ZeroMemory(&attributes, sizeof(attributes));
        attributes.nLength = sizeof(attributes);

        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1, &security, NULL))
        {
            LOG_WARNING("[TrapShack Fans] Fan bridge could not set up its security, not starting");
            return;
        }

        attributes.lpSecurityDescriptor = security;

        while(!stopping)
        {
            HANDLE pipe = CreateNamedPipeW(PIPE_NAME, PIPE_ACCESS_DUPLEX,
                                           PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                           PIPE_UNLIMITED_INSTANCES, 64 * 1024, 64 * 1024, 0, &attributes);

            if(pipe == INVALID_HANDLE_VALUE)
            {
                Sleep(500);
                continue;
            }

            BOOL connected = ConnectNamedPipe(pipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);

            if(connected && !stopping)
            {
                std::string request;
                char        buffer[4096];
                DWORD       read = 0;
                BOOL        ok;

                do
                {
                    ok = ReadFile(pipe, buffer, sizeof(buffer), &read, NULL);
                    if(read > 0)
                    {
                        request.append(buffer, read);
                    }
                }
                while(!ok && GetLastError() == ERROR_MORE_DATA && request.size() < 64 * 1024);

                std::string reply   = Handle(request);
                DWORD       written = 0;

                WriteFile(pipe, reply.data(), (DWORD)reply.size(), &written, NULL);
                FlushFileBuffers(pipe);
            }

            DisconnectNamedPipe(pipe);
            CloseHandle(pipe);
        }

        LocalFree(security);
    }
}

void Start()
{
    if(server != nullptr)
    {
        return;
    }

    stopping = false;
    server   = new std::thread(Serve);
}

void Stop()
{
    if(server == nullptr)
    {
        return;
    }

    stopping = true;

    /*-----------------------------------------------------*\
    | Wake the server out of ConnectNamedPipe               |
    \*-----------------------------------------------------*/
    char  reply[64];
    DWORD read = 0;
    CallNamedPipeW(PIPE_NAME, (LPVOID)"{}", 2, reply, sizeof(reply), &read, 500);

    if(server->joinable())
    {
        server->join();
    }

    delete server;
    server = nullptr;
}
#else
void Start() {}
void Stop()  {}
#endif

}
