/*---------------------------------------------------------*\
| TrapShackCoolers.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackCoolers.h"
#include "TrapShackCoolerHub.h"
#include "HidapiChannel.h"
#include "WinUsbBulk.h"
#include "LogManager.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
#include <hidapi.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

namespace TrapShackCoolers
{

namespace
{
    const DWORD                 TICK_MS             = 100;
    const unsigned int          RESCAN_TICKS        = 300;      /* 30 s */
    const unsigned int          PLAYER_TICKS        = 10;       /* 1 s */
    const size_t                LONGEST_REQUEST     = 16u * 1024u * 1024u;
    const uint16_t              LARGEST_SIDE        = 2048;
    const DWORD                 PLAYER_EXIT_WAIT_MS = 3000;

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

                    /* Key: vid-pid-serial, lower case letters and digits only */
                    std::string serial;
                    for(const wchar_t* c = info->serial_number; c != nullptr && *c != L'\0' && serial.size() < 32; c++)
                    {
                        if(*c < 128 && std::isalnum((int)*c))
                        {
                            serial.push_back((char)std::tolower((int)*c));
                        }
                    }

                    char key[96];
                    snprintf(key, sizeof(key), "%04x-%04x-%s", info->vendor_id, info->product_id, serial.empty() ? "unit" : serial.c_str());

                    found.push_back({ key, { info->vendor_id, info->product_id }, info->path });
                }

                hid_free_enumeration(list);
            }

            return(found);
        }

        std::optional<aio::Ports> Open(const aio::Candidate& candidate) override
        {
            hid_device* device = hid_open_path(candidate.place.c_str());

            if(device == nullptr)
            {
                LOG_WARNING("[TrapShack Coolers] %s: could not open its HID interface", candidate.key.c_str());
                return(std::nullopt);
            }

            aio::Ports  ports;
            std::string reason;

            ports.hid  = std::make_unique<aio::HidapiChannel>((hid_device_*)device);
            ports.bulk = aio::WinUsbBulk::Open(candidate.id.vid, candidate.id.pid, reason);

            if(!ports.bulk)
            {
                LOG_WARNING("[TrapShack Coolers] %s: screen not available, %s", candidate.key.c_str(), reason.c_str());
            }

            LOG_INFO("[TrapShack Coolers] %s: opened", candidate.key.c_str());
            return(ports);
        }

        void Pause(std::chrono::milliseconds time) override
        {
            Sleep((DWORD)time.count());
        }

        aio::Clock::time_point Now() override
        {
            return(aio::Clock::now());
        }
    };

    WindowsPlatform*        platform    = nullptr;
    aio::CoolerHub*         hub         = nullptr;
    HANDLE                  stop_event  = NULL;
    std::atomic<bool>       stopping(false);
    std::thread*            worker      = nullptr;
    std::thread*            server      = nullptr;

    /*-----------------------------------------------------*\
    | The screen player: TrapShackRGB.exe --screen-player,  |
    | a child in a job so it never outlives the service     |
    \*-----------------------------------------------------*/
    struct Player
    {
        HANDLE          process     = NULL;
        HANDLE          job         = NULL;
        HANDLE          to_player   = NULL;
        HANDLE          from_player = NULL;
        std::thread     reader;
        std::string     last_script;
    };

    Player              player;
    unsigned int        player_failures = 0;
    unsigned int        player_wait     = 0;

    bool ReadAll(HANDLE pipe, void* data, DWORD size)
    {
        char* at = (char*)data;

        while(size > 0)
        {
            DWORD got = 0;
            if(!ReadFile(pipe, at, size, &got, NULL) || got == 0)
            {
                return(false);
            }
            at   += got;
            size -= got;
        }
        return(true);
    }

    void ReadFrames(HANDLE pipe)
    {
        for(;;)
        {
            char     magic[4];
            uint16_t key_length = 0;

            if(!ReadAll(pipe, magic, 4) || std::memcmp(magic, PLAYER_MAGIC, 4) != 0 || !ReadAll(pipe, &key_length, 2) || key_length == 0 || key_length > 96)
            {
                return;
            }

            std::string key(key_length, '\0');
            uint16_t    size[2] = { 0, 0 };

            if(!ReadAll(pipe, &key[0], key_length) || !ReadAll(pipe, size, 4) || size[0] == 0 || size[1] == 0 || size[0] > LARGEST_SIDE || size[1] > LARGEST_SIDE)
            {
                return;
            }

            aio::Frame frame(size[0], size[1]);
            if(!ReadAll(pipe, frame.rgba.data(), (DWORD)frame.rgba.size()))
            {
                return;
            }

            hub->PlayerFrame(key, std::move(frame));
        }
    }

    void StopPlayer()
    {
        if(player.process == NULL)
        {
            return;
        }

        /* No more input: the player finishes on its own */
        CloseHandle(player.to_player);
        if(WaitForSingleObject(player.process, PLAYER_EXIT_WAIT_MS) != WAIT_OBJECT_0)
        {
            TerminateJobObject(player.job, 1);
        }

        if(player.reader.joinable())
        {
            player.reader.join();
        }

        CloseHandle(player.from_player);
        CloseHandle(player.process);
        CloseHandle(player.job);
        player = Player();
    }

    bool StartPlayer()
    {
        SECURITY_ATTRIBUTES inherit = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
        HANDLE              child_in = NULL, child_out = NULL;

        if(!CreatePipe(&child_in, &player.to_player, &inherit, 0))
        {
            return(false);
        }
        if(!CreatePipe(&player.from_player, &child_out, &inherit, 1024 * 1024))
        {
            CloseHandle(child_in);
            CloseHandle(player.to_player);
            player.to_player = NULL;
            return(false);
        }
        SetHandleInformation(player.to_player, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(player.from_player, HANDLE_FLAG_INHERIT, 0);

        /*-------------------------------------------------*\
        | The child gets exactly its two pipe ends, nothing |
        | else the service holds                            |
        \*-------------------------------------------------*/
        HANDLE  handles[2] = { child_in, child_out };
        SIZE_T  size       = 0;
        InitializeProcThreadAttributeList(NULL, 1, 0, &size);
        std::vector<char> attributes(size);
        LPPROC_THREAD_ATTRIBUTE_LIST list = (LPPROC_THREAD_ATTRIBUTE_LIST)attributes.data();

        bool ok = InitializeProcThreadAttributeList(list, 1, 0, &size)
               && UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), NULL, NULL);

        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        std::wstring command = L"\"" + std::wstring(exe) + L"\" --screen-player";

        STARTUPINFOEXW      startup;
        PROCESS_INFORMATION process;
        ZeroMemory(&startup, sizeof(startup));
        ZeroMemory(&process, sizeof(process));
        startup.StartupInfo.cb          = sizeof(startup);
        startup.StartupInfo.dwFlags     = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput   = child_in;
        startup.StartupInfo.hStdOutput  = child_out;
        startup.StartupInfo.hStdError   = NULL;
        startup.lpAttributeList         = list;

        player.job = CreateJobObjectW(NULL, NULL);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
        ZeroMemory(&limits, sizeof(limits));
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        ok = ok && player.job != NULL && SetInformationJobObject(player.job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));

        ok = ok && CreateProcessW(exe, &command[0], NULL, NULL, TRUE,
                                  CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT,
                                  NULL, NULL, &startup.StartupInfo, &process);

        DeleteProcThreadAttributeList(list);
        CloseHandle(child_in);
        CloseHandle(child_out);

        if(!ok)
        {
            LOG_WARNING("[TrapShack Coolers] Could not start the screen player (error %lu)", GetLastError());
            CloseHandle(player.to_player);
            CloseHandle(player.from_player);
            if(player.job != NULL)
            {
                CloseHandle(player.job);
            }
            player = Player();
            return(false);
        }

        AssignProcessToJobObject(player.job, process.hProcess);
        ResumeThread(process.hThread);
        CloseHandle(process.hThread);

        player.process = process.hProcess;
        player.reader  = std::thread(ReadFrames, player.from_player);
        LOG_INFO("[TrapShack Coolers] Screen player started");
        return(true);
    }

    /*-----------------------------------------------------*\
    | Once a second: the player runs exactly while a live   |
    | face or GIF is chosen, and hears the latest readings  |
    \*-----------------------------------------------------*/
    void TendPlayer()
    {
        std::string script  = hub->PlayerScript();
        bool        wanted  = script.find("\"screens\":[]") == std::string::npos;

        if(player.process != NULL && WaitForSingleObject(player.process, 0) == WAIT_OBJECT_0)
        {
            LOG_WARNING("[TrapShack Coolers] Screen player stopped");
            StopPlayer();
            player_failures++;
            player_wait = (std::min)(60u, 5u * player_failures);
        }

        if(!wanted)
        {
            StopPlayer();
            player_failures = 0;
            return;
        }

        if(player.process == NULL)
        {
            if(player_wait > 0)
            {
                player_wait--;
                return;
            }
            if(!StartPlayer())
            {
                player_failures++;
                player_wait = (std::min)(60u, 5u * player_failures);
                return;
            }
        }

        std::string line  = script + "\n";
        DWORD       wrote = 0;
        if(!WriteFile(player.to_player, line.data(), (DWORD)line.size(), &wrote, NULL))
        {
            StopPlayer();
        }
    }

    void Work()
    {
        unsigned int ticks = 0;

        hub->Rescan();

        while(WaitForSingleObject(stop_event, TICK_MS) == WAIT_TIMEOUT)
        {
            ticks++;

            if(ticks % RESCAN_TICKS == 0)
            {
                hub->Rescan();
            }

            hub->Tick();

            if(ticks % PLAYER_TICKS == 0)
            {
                TendPlayer();
            }
        }

        StopPlayer();
    }

    /*-----------------------------------------------------*\
    | The app's pipe: signed-in users may read and change   |
    | their coolers, as with Fan Control                    |
    \*-----------------------------------------------------*/
    void Serve()
    {
        SECURITY_ATTRIBUTES  attributes;
        PSECURITY_DESCRIPTOR security = NULL;

        ZeroMemory(&attributes, sizeof(attributes));
        attributes.nLength = sizeof(attributes);

        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)", SDDL_REVISION_1, &security, NULL))
        {
            LOG_WARNING("[TrapShack Coolers] Could not set up the app's pipe security, not serving the app");
            return;
        }

        attributes.lpSecurityDescriptor = security;

        while(!stopping)
        {
            HANDLE pipe = CreateNamedPipeW(PIPE_NAME, PIPE_ACCESS_DUPLEX,
                                           PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                           PIPE_UNLIMITED_INSTANCES, 256 * 1024, 1024 * 1024, 0, &attributes);

            if(pipe == INVALID_HANDLE_VALUE)
            {
                Sleep(500);
                continue;
            }

            BOOL connected = ConnectNamedPipe(pipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);

            if(connected && !stopping)
            {
                std::string request;
                std::vector<char> buffer(64 * 1024);
                DWORD       read = 0;
                BOOL        ok;

                do
                {
                    ok = ReadFile(pipe, buffer.data(), (DWORD)buffer.size(), &read, NULL);
                    if(read > 0)
                    {
                        request.append(buffer.data(), read);
                    }
                }
                while(!ok && GetLastError() == ERROR_MORE_DATA && request.size() < LONGEST_REQUEST);

                std::string reply   = (ok && !request.empty()) ? hub->Handle(request) : std::string("{\"ok\":false,\"error\":\"too large\"}");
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

void Start(const std::wstring& config_dir)
{
    if(worker != nullptr)
    {
        return;
    }

    stopping   = false;
    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    platform   = new WindowsPlatform();
    hub        = new aio::CoolerHub(*platform, std::filesystem::path(config_dir) / L"coolers");
    worker     = new std::thread(Work);
    server     = new std::thread(Serve);
}

void Stop()
{
    if(worker == nullptr)
    {
        return;
    }

    stopping = true;
    SetEvent(stop_event);
    worker->join();

    /* Wake the server out of ConnectNamedPipe */
    char  reply[64];
    DWORD read = 0;
    CallNamedPipeW(PIPE_NAME, (LPVOID)"{}", 2, reply, sizeof(reply), &read, 500);
    server->join();

    /* Pumps and fans to their safe level, screens to their own display */
    hub->Close();

    delete worker;
    delete server;
    delete hub;
    delete platform;
    CloseHandle(stop_event);
    worker     = nullptr;
    server     = nullptr;
    hub        = nullptr;
    platform   = nullptr;
    stop_event = NULL;
}

std::string Transact(const std::string& request, unsigned int timeout_ms)
{
    const DWORD access = FILE_READ_DATA | FILE_READ_ATTRIBUTES | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;

    HANDLE pipe = CreateFileW(PIPE_NAME, access, 0, NULL, OPEN_EXISTING, 0, NULL);

    if((pipe == INVALID_HANDLE_VALUE) && (GetLastError() == ERROR_PIPE_BUSY) && WaitNamedPipeW(PIPE_NAME, timeout_ms))
    {
        pipe = CreateFileW(PIPE_NAME, access, 0, NULL, OPEN_EXISTING, 0, NULL);
    }

    if(pipe == INVALID_HANDLE_VALUE)
    {
        return(std::string());
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, NULL, NULL);

    std::string reply;
    DWORD       written = 0;

    if(WriteFile(pipe, request.data(), (DWORD)request.size(), &written, NULL))
    {
        std::vector<char> buffer(64 * 1024);
        DWORD             read = 0;
        BOOL              ok;

        do
        {
            ok = ReadFile(pipe, buffer.data(), (DWORD)buffer.size(), &read, NULL);
            if(read > 0)
            {
                reply.append(buffer.data(), read);
            }
        }
        while(!ok && GetLastError() == ERROR_MORE_DATA);
    }

    CloseHandle(pipe);
    return(reply);
}

}
