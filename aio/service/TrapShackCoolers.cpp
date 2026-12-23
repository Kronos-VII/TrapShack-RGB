/*---------------------------------------------------------*\
| TrapShackCoolers.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackCoolers.h"
#include "TrapShackCoolerHub.h"
#include "TrapShackFanHost.h"
#include "TrapShackPipe.h"
#include "TrapShackPlayerProcess.h"
#include "ArmouryPrograms.h"
#include "HidapiChannel.h"
#include "UsbSerial.h"
#include "WindowsJpeg.h"
#include "WinUsbBulk.h"
#include "LogManager.h"
#include "nlohmann/json.hpp"

#include <hidapi.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cctype>
#include <cwchar>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace TrapShackCoolers
{

namespace
{
    const DWORD                 ARMOURY_MS          = 3000;
    const DWORD                 TICK_MS             = 100;
    const ULONGLONG             RESCAN_MS           = 30000;
    const DWORD                 PLAYER_MS           = 1000;
    const DWORD                 SUSPEND_MS          = 2000;
    const DWORD                 ASLEEP_MS           = 30000;    /* awake this long without being told so: carry on */
    const unsigned int          PLAYER_RETRY_S      = 5;        /* longer each time it fails */
    const unsigned int          PLAYER_RETRY_MAX_S  = 60;
    const unsigned int          TEMPERATURES_MS     = 500;      /* how long Fan Control has to answer */
    const size_t                LONGEST_REQUEST     = 24u * 1024u * 1024u;      /* a 16 MB GIF as base64 */

    /*-----------------------------------------------------*\
    | The real hardware                                     |
    \*-----------------------------------------------------*/
    class WindowsPlatform : public aio::Platform
    {
    public:
        std::vector<aio::Candidate> Scan(const aio::Registry& known) override
        {
            std::vector<aio::Candidate> found;

            for(uint16_t vendor : known.Vendors())
            {
                hid_device_info* list = hid_enumerate(vendor, 0);

                for(hid_device_info* info = list; info != nullptr; info = info->next)
                {
                    const aio::DeviceModel* model = known.Find({ info->vendor_id, info->product_id });

                    if(model == nullptr || (model->hid_interface >= 0 && info->interface_number != model->hid_interface))
                    {
                        continue;
                    }

                    std::wstring known_serial = aio::UsbSerial(info->path);
                    if(known_serial.empty() && info->serial_number != nullptr)
                    {
                        known_serial = info->serial_number;
                    }

                    found.push_back({ Key(model->id, known_serial), model->id, info->path });
                }

                hid_free_enumeration(list);
            }

            for(const aio::DeviceModel& model : known.Models())
            {
                if(model.driver != aio::DriverKind::Turzx)
                {
                    continue;
                }

                for(const std::wstring& name : aio::WinUsbBulk::Find(UsbName(model.id) + L"\\"))
                {
                    /* One with a & in it is Windows' own: the device has no serial number */
                    const std::wstring serial = name.substr(name.rfind(L'\\') + 1);
                    std::string        place;
                    std::transform(name.begin(), name.end(), std::back_inserter(place), [](wchar_t c) { return((char)c); });

                    found.push_back({ Key(model.id, serial.find(L'&') == std::wstring::npos ? serial : std::wstring()), model.id, place });
                }
            }

            return(found);
        }

        std::optional<aio::Ports> Open(const aio::Candidate& candidate) override
        {
            aio::Ports  ports;
            std::string reason;

            /* A screen of its own: its place is its Windows name, not a HID path */
            if(candidate.place.compare(0, 4, "USB\\") == 0)
            {
                ports.bulk = aio::WinUsbBulk::Open(std::wstring(candidate.place.begin(), candidate.place.end()), reason);

                Report(candidate.key, ports.bulk ? "opened" : reason);
                return(ports.bulk ? std::optional<aio::Ports>(std::move(ports)) : std::nullopt);
            }

            hid_device* device = hid_open_path(candidate.place.c_str());

            if(device == nullptr)
            {
                Report(candidate.key, "could not open its HID interface");
                return(std::nullopt);
            }

            ports.hid  = std::make_unique<aio::HidapiChannel>((hid_device_*)device);
            ports.bulk = aio::WinUsbBulk::Open(UsbName(candidate.id) + L"&MI_00", reason);

            Report(candidate.key, ports.bulk ? "opened" : "opened, but its screen is not available: " + reason);
            return(ports);
        }

        std::vector<uint8_t> Jpeg(const aio::Frame& frame, int quality) override
        {
            return(aio::WindowsJpeg(frame, quality));
        }

        void Pause(std::chrono::milliseconds time) override
        {
            Sleep((DWORD)time.count());
        }

        aio::Clock::time_point Now() override
        {
            return(aio::Clock::now());
        }

    private:
        static std::wstring UsbName(aio::UsbId id)
        {
            wchar_t name[32];
            swprintf(name, 32, L"USB\\VID_%04X&PID_%04X", id.vid, id.pid);
            return(name);
        }

        /* vid-pid-serial, lower case letters and digits only */
        static std::string Key(aio::UsbId id, const std::wstring& full_serial)
        {
            std::string serial;
            for(size_t i = 0; i < full_serial.size() && serial.size() < 32; i++)
            {
                if(full_serial[i] < 128 && std::isalnum((int)full_serial[i]))
                {
                    serial.push_back((char)std::tolower((int)full_serial[i]));
                }
            }

            char key[96];
            snprintf(key, sizeof(key), "%04x-%04x-%s", id.vid, id.pid, serial.empty() ? "unit" : serial.c_str());
            return(key);
        }

        /*-------------------------------------------------*\
        | Opening is tried again and again: say only what   |
        | changed                                           |
        \*-------------------------------------------------*/
        void Report(const std::string& key, const std::string& text)
        {
            if(reported[key] != text)
            {
                reported[key] = text;
                LOG_INFO("[TrapShack Coolers] %s: %s", key.c_str(), text.c_str());
            }
        }

        std::map<std::string, std::string> reported;
    };

    WindowsPlatform*        platform    = nullptr;
    aio::CoolerHub*         hub         = nullptr;
    HANDLE                  stop_event  = NULL;
    std::atomic<bool>       pc_stops(false);        /* set before stop_event: Windows shuts down */
    HANDLE                  frame_event = NULL;     /* the player drew something */
    HANDLE                  sleep_event = NULL;
    HANDLE                  slept_event = NULL;
    HANDLE                  wake_event  = NULL;
    std::mutex              running;                /* Windows reports sleep on a thread of its own */
    std::thread*            worker      = nullptr;
    std::thread*            server      = nullptr;
    std::thread*            armoury     = nullptr;
    std::thread*            keeper      = nullptr;

    void LogScreensOff(bool all_off)
    {
        if(all_off)
        {
            LOG_INFO("[TrapShack Coolers] The PC goes off: screens that go with it are off");
        }
        else
        {
            LOG_WARNING("[TrapShack Coolers] The PC goes off: a screen did not take the command to go with it");
        }
    }

    /*-----------------------------------------------------*\
    | CPU and graphics card readings, for the faces         |
    \*-----------------------------------------------------*/
    aio::Temperatures ReadTemperatures()
    {
        nlohmann::json    status = nlohmann::json::parse(TrapShackFanHost::Transact("{\"cmd\":\"status\"}", TEMPERATURES_MS), nullptr, false);
        aio::Temperatures temperatures;

        auto read = [&status](const char* name)
        {
            return(status.is_object() && status.contains(name) && status[name].is_number() ? std::optional<double>(status[name].get<double>()) : std::nullopt);
        };
        temperatures.cpu      = read("cpu");
        temperatures.gpu      = read("gpu");
        temperatures.cpu_load = read("cpu_load");
        temperatures.gpu_load = read("gpu_load");
        return(temperatures);
    }

    /*-----------------------------------------------------*\
    | Once a second: the player runs exactly while a live   |
    | face or GIF is chosen, and hears the latest readings  |
    \*-----------------------------------------------------*/
    class PlayerKeeper
    {
    public:
        void Tend()
        {
            if(player.Ended())
            {
                Failed("it stopped");
            }

            if(!hub->PlayerWanted())
            {
                player.Stop();
                failures = 0;
                wait     = 0;
                return;
            }

            if(wait > 0)
            {
                wait--;
                return;
            }

            if(!player.Started() && !Start())
            {
                return;
            }

            if(!player.Send(hub->PlayerScript(ReadTemperatures()) + "\n"))
            {
                Failed("it stopped listening");
            }
        }

    private:
        bool Start()
        {
            wchar_t exe[MAX_PATH];
            GetModuleFileNameW(NULL, exe, MAX_PATH);

            std::string reason;
            if(!player.Start(exe, reason))
            {
                Failed(reason);
                return(false);
            }

            LOG_INFO("[TrapShack Coolers] Screen player started");
            return(true);
        }

        void Failed(const std::string& why)
        {
            player.Stop();
            failures++;
            wait = (std::min)(PLAYER_RETRY_MAX_S, PLAYER_RETRY_S * failures);
            LOG_WARNING("[TrapShack Coolers] Screen player: %s. Trying again in %u s", why.c_str(), wait);
        }

        TrapShackPlayerProcess  player{[](const std::string& key, aio::Frame frame)
        {
            hub->PlayerFrame(key, std::move(frame));
            SetEvent(frame_event);
        }};
        unsigned int            failures = 0;
        unsigned int            wait     = 0;       /* seconds until the next try */
    };

    void Work()
    {
        HANDLE    wakes[3]    = { stop_event, sleep_event, frame_event };
        HANDLE    morning[2]  = { stop_event, wake_event };
        ULONGLONG next_rescan = 0;
        DWORD     why;

        while((why = WaitForMultipleObjects(3, wakes, FALSE, TICK_MS)) != WAIT_OBJECT_0)
        {
            if(why == WAIT_OBJECT_0 + 1)
            {
                LogScreensOff(hub->Sleep());
                SetEvent(slept_event);
                if(WaitForMultipleObjects(2, morning, FALSE, ASLEEP_MS) == WAIT_OBJECT_0)
                {
                    return;
                }
            }

            ULONGLONG now = GetTickCount64();

            if(now >= next_rescan)
            {
                next_rescan = now + RESCAN_MS;
                hub->Rescan();
            }

            hub->Tick();
        }
    }

    /*-----------------------------------------------------*\
    | On its own: Fan Control can take a moment to answer,  |
    | and a GIF would stutter every second                  |
    \*-----------------------------------------------------*/
    void TendPlayer()
    {
        PlayerKeeper player;

        do
        {
            player.Tend();
        }
        while(WaitForSingleObject(stop_event, PLAYER_MS) != WAIT_OBJECT_0);
    }

    /*-----------------------------------------------------*\
    | On its own: stopping another program can take seconds |
    \*-----------------------------------------------------*/
    void TendArmoury()
    {
        aio::ArmouryPrograms programs(stop_event);
        aio::ArmouryPause    pause(programs);

        while(WaitForSingleObject(stop_event, ARMOURY_MS) != WAIT_OBJECT_0)
        {
            if(pause.Tend(hub->ArmouryPaused(), hub->AsusChecking()))
            {
                hub->AsusAnswered();
            }
        }

        /* TrapShack stops: Armoury Crate may run the cooler again. Not while */
        /* the PC shuts down: it would come up and find a screen to light.    */
        /* It starts with Windows by itself                                   */
        if(!pc_stops)
        {
            pause.Tend(false);
        }
    }

    /*-----------------------------------------------------*\
    | The app's pipe: signed-in users may read and change   |
    | their coolers, as with Fan Control                    |
    \*-----------------------------------------------------*/
    void Serve()
    {
        TrapShackPipe::Serve({ PIPE_NAME, L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)", LONGEST_REQUEST,
                               [](const std::string& request) { return(hub->Handle(request)); } }, stop_event);
    }
}

void Start(const std::wstring& config_dir)
{
    std::lock_guard<std::mutex> lock(running);

    if(worker != nullptr)
    {
        return;
    }

    stop_event  = CreateEventW(NULL, TRUE, FALSE, NULL);
    frame_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    sleep_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    slept_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    wake_event  = CreateEventW(NULL, FALSE, FALSE, NULL);
    platform    = new WindowsPlatform();
    hub         = new aio::CoolerHub(*platform, std::filesystem::path(config_dir) / L"coolers");
    worker      = new std::thread(Work);
    server      = new std::thread(Serve);
    armoury     = new std::thread(TendArmoury);
    keeper      = new std::thread(TendPlayer);
}

void Suspend()
{
    std::lock_guard<std::mutex> lock(running);

    if(worker != nullptr)
    {
        ResetEvent(wake_event);
        ResetEvent(slept_event);
        SetEvent(sleep_event);
        WaitForSingleObject(slept_event, SUSPEND_MS);
    }
}

void Resume()
{
    std::lock_guard<std::mutex> lock(running);

    if(worker != nullptr)
    {
        SetEvent(wake_event);
    }
}

void Stop(bool pc_off)
{
    std::lock_guard<std::mutex> lock(running);

    if(worker == nullptr)
    {
        return;
    }

    pc_stops = pc_off;
    SetEvent(stop_event);
    worker->join();

    /* Pumps and fans to their safe level, screens to their own display. First: nothing may hold this up */
    const bool screens_off = hub->Close(pc_off);
    if(pc_off)
    {
        LogScreensOff(screens_off);
    }

    server->join();
    armoury->join();
    keeper->join();

    delete worker;
    delete server;
    delete armoury;
    delete keeper;
    delete hub;
    delete platform;
    CloseHandle(stop_event);
    CloseHandle(frame_event);
    CloseHandle(sleep_event);
    CloseHandle(slept_event);
    CloseHandle(wake_event);
    worker      = nullptr;
    server      = nullptr;
    armoury     = nullptr;
    keeper      = nullptr;
    hub         = nullptr;
    platform    = nullptr;
    stop_event  = NULL;
    frame_event = NULL;
    sleep_event = NULL;
    slept_event = NULL;
    wake_event  = NULL;
}

std::string Transact(const std::string& request, unsigned int timeout_ms)
{
    return(TrapShackPipe::Transact(PIPE_NAME, request, timeout_ms));
}

}
