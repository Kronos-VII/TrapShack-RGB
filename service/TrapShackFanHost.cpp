/*---------------------------------------------------------*\
| TrapShackFanHost.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanHost.h"
#include "LogManager.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <thread>
#include <vector>

namespace TrapShackFanHost
{

namespace
{
    HANDLE          stop_event  = NULL;
    std::thread*    worker      = nullptr;

    std::wstring HelperPath()
    {
        wchar_t buffer[MAX_PATH * 2];
        DWORD   length = GetModuleFileNameW(NULL, buffer, (DWORD)(sizeof(buffer) / sizeof(buffer[0])));
        std::wstring exe(buffer, length);

        return(exe.substr(0, exe.find_last_of(L"\\/") + 1) + L"fans\\TrapShackFans.exe");
    }

    void Supervise(std::wstring config_dir)
    {
        std::wstring helper  = HelperPath();
        std::wstring config  = config_dir;

        if(!config.empty() && (config.back() != L'\\') && (config.back() != L'/'))
        {
            config += L"\\";
        }

        config += L"fans.json";

        if(GetFileAttributesW(helper.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            LOG_INFO("[TrapShack Fans] Fan Control is not part of this build, skipping");
            return;
        }

        unsigned int failures = 0;

        while(WaitForSingleObject(stop_event, 0) != WAIT_OBJECT_0)
        {
            std::wstring command = L"\"" + helper + L"\" --config \"" + config + L"\" --parent " + std::to_wstring(GetCurrentProcessId());
            std::vector<wchar_t> command_line(command.begin(), command.end());
            command_line.push_back(L'\0');

            STARTUPINFOW        startup;
            PROCESS_INFORMATION process;

            ZeroMemory(&startup, sizeof(startup));
            ZeroMemory(&process, sizeof(process));
            startup.cb = sizeof(startup);

            /*---------------------------------------------*\
            | Normal priority: the service itself runs      |
            | below normal, fans must never wait on games   |
            \*---------------------------------------------*/
            if(!CreateProcessW(helper.c_str(), command_line.data(), NULL, NULL, FALSE,
                               CREATE_NO_WINDOW | NORMAL_PRIORITY_CLASS, NULL, NULL, &startup, &process))
            {
                LOG_WARNING("[TrapShack Fans] Could not start Fan Control (error %lu)", GetLastError());
                failures++;
            }
            else
            {
                LOG_INFO("[TrapShack Fans] Fan Control started");
                CloseHandle(process.hThread);

                HANDLE waits[2] = { stop_event, process.hProcess };
                DWORD  which    = WaitForMultipleObjects(2, waits, FALSE, INFINITE);

                if(which == WAIT_OBJECT_0)
                {
                    /*-------------------------------------*\
                    | Service stopping: ask nicely so the   |
                    | fans go back to the BIOS, then wait   |
                    \*-------------------------------------*/
                    Transact("{\"cmd\":\"shutdown\"}", 1500);

                    if(WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0)
                    {
                        TerminateProcess(process.hProcess, 1);
                    }

                    CloseHandle(process.hProcess);
                    break;
                }

                DWORD exit_code = 0;
                GetExitCodeProcess(process.hProcess, &exit_code);
                CloseHandle(process.hProcess);

                LOG_WARNING("[TrapShack Fans] Fan Control stopped (code %lu), restarting", exit_code);

                /*-----------------------------------------*\
                | Another copy already runs (code 2): wait  |
                | longer before trying again                |
                \*-----------------------------------------*/
                failures = (exit_code == 2) ? (std::max)(failures, 6u) : failures + 1;
            }

            DWORD delay = (DWORD)(std::min)(60000u, 2000u * (failures + 1));

            if(WaitForSingleObject(stop_event, delay) == WAIT_OBJECT_0)
            {
                break;
            }
        }
    }
}

void Start(const std::wstring& config_dir)
{
    if(worker != nullptr)
    {
        return;
    }

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    worker     = new std::thread(Supervise, config_dir);
}

void Stop()
{
    if(worker == nullptr)
    {
        return;
    }

    SetEvent(stop_event);

    if(worker->joinable())
    {
        worker->join();
    }

    delete worker;
    worker = nullptr;

    CloseHandle(stop_event);
    stop_event = NULL;
}

std::string Transact(const std::string& request, unsigned int timeout_ms)
{
    /*-----------------------------------------------------*\
    | Ask only for what a request needs (no READ_CONTROL),  |
    | so a normal signed-in user can always connect         |
    \*-----------------------------------------------------*/
    const DWORD access = FILE_READ_DATA | FILE_READ_ATTRIBUTES | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;

    HANDLE pipe = CreateFileW(PIPE_NAME, access, 0, NULL, OPEN_EXISTING, 0, NULL);

    if((pipe == INVALID_HANDLE_VALUE) && (GetLastError() == ERROR_PIPE_BUSY))
    {
        if(WaitNamedPipeW(PIPE_NAME, timeout_ms))
        {
            pipe = CreateFileW(PIPE_NAME, access, 0, NULL, OPEN_EXISTING, 0, NULL);
        }
    }

    if(pipe == INVALID_HANDLE_VALUE)
    {
        return(std::string());
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, NULL, NULL);

    std::vector<char> reply(256 * 1024);
    DWORD             read = 0;
    std::string       answer;

    if(TransactNamedPipe(pipe, (LPVOID)request.data(), (DWORD)request.size(), reply.data(), (DWORD)reply.size(), &read, NULL))
    {
        answer.assign(reply.data(), read);
    }

    CloseHandle(pipe);

    return(answer);
}

}
