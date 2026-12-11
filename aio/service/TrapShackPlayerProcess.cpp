/*---------------------------------------------------------*\
| TrapShackPlayerProcess.cpp                                |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPlayerProcess.h"

#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
    const uint16_t  LARGEST_SIDE    = 2048;
    const uint16_t  LONGEST_KEY     = 96;
    const DWORD     EXIT_WAIT_MS    = 3000;
    const DWORD     TO_PLAYER_BYTES = 64 * 1024;
    const DWORD     FRAME_BYTES     = 1024 * 1024;

    std::string Failure(const char* what)
    {
        return(std::string(what) + " (error " + std::to_string(GetLastError()) + ")");
    }

    void Close(HANDLE& handle)
    {
        if(handle != NULL)
        {
            CloseHandle(handle);
            handle = NULL;
        }
    }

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

    /*-----------------------------------------------------*\
    | LOCAL SERVICE, with every privilege taken away        |
    \*-----------------------------------------------------*/
    HANDLE LowRightsToken()
    {
        HANDLE account    = NULL;
        HANDLE restricted = NULL;

        if(!LogonUserW(L"LOCAL SERVICE", L"NT AUTHORITY", NULL, LOGON32_LOGON_SERVICE, LOGON32_PROVIDER_DEFAULT, &account))
        {
            return(NULL);
        }

        if(!CreateRestrictedToken(account, DISABLE_MAX_PRIVILEGE, 0, NULL, 0, NULL, 0, NULL, &restricted))
        {
            restricted = NULL;
        }

        CloseHandle(account);
        return(restricted);
    }
}

TrapShackPlayerProcess::TrapShackPlayerProcess(FrameHandler new_on_frame) : on_frame(std::move(new_on_frame))
{
}

TrapShackPlayerProcess::~TrapShackPlayerProcess()
{
    Stop();
}

bool TrapShackPlayerProcess::Start(const std::wstring& program, std::string& reason)
{
    SECURITY_ATTRIBUTES inherit   = { sizeof(inherit), NULL, TRUE };
    HANDLE              child_in  = NULL;
    HANDLE              child_out = NULL;

    bool ok = CreatePipe(&child_in, &to_player, &inherit, TO_PLAYER_BYTES) && CreatePipe(&from_player, &child_out, &inherit, FRAME_BYTES);

    if(ok)
    {
        /* Never wait for a player that stopped listening */
        DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
        ok = SetNamedPipeHandleState(to_player, &mode, NULL, NULL)
          && SetHandleInformation(to_player, HANDLE_FLAG_INHERIT, 0)
          && SetHandleInformation(from_player, HANDLE_FLAG_INHERIT, 0);
    }

    if(!ok)
    {
        reason = Failure("no pipes for it");
    }
    ok = ok && Launch(program, child_in, child_out, reason);

    Close(child_in);
    Close(child_out);

    if(!ok)
    {
        Close(process);
        Close(job);
        Close(to_player);
        Close(from_player);
        return(false);
    }

    reader = std::thread(&TrapShackPlayerProcess::ReadFrames, this);
    return(true);
}

bool TrapShackPlayerProcess::Launch(const std::wstring& program, HANDLE child_in, HANDLE child_out, std::string& reason)
{
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

    job = CreateJobObjectW(NULL, NULL);
    if(job == NULL || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
    {
        reason = Failure("no job for it");
        return(false);
    }

    HANDLE token = LowRightsToken();
    if(token == NULL)
    {
        reason = Failure("no low-rights account to run it under");
        return(false);
    }

    /*-----------------------------------------------------*\
    | The child gets exactly its two pipe ends, nothing     |
    | else the service holds                                |
    \*-----------------------------------------------------*/
    HANDLE            handles[2] = { child_in, child_out };
    SIZE_T            size       = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    std::vector<char> attributes(size);

    /* An empty desktop name: one of its own, not the service's */
    wchar_t             desktop[] = L"";
    std::wstring        command   = L"\"" + program + L"\" --screen-player";
    STARTUPINFOEXW      startup   = {};
    PROCESS_INFORMATION child     = {};

    startup.lpAttributeList         = (LPPROC_THREAD_ATTRIBUTE_LIST)attributes.data();
    startup.StartupInfo.cb          = sizeof(startup);
    startup.StartupInfo.lpDesktop   = desktop;
    startup.StartupInfo.dwFlags     = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput   = child_in;
    startup.StartupInfo.hStdOutput  = child_out;

    bool listed = InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size);
    bool ok     = listed
               && UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), NULL, NULL)
               && CreateProcessAsUserW(token, program.c_str(), &command[0], NULL, NULL, TRUE,
                                       CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT,
                                       NULL, NULL, &startup.StartupInfo, &child);

    if(!ok)
    {
        reason = Failure("Windows would not start it");
    }
    if(listed)
    {
        DeleteProcThreadAttributeList(startup.lpAttributeList);
    }
    CloseHandle(token);

    if(!ok)
    {
        return(false);
    }

    process = child.hProcess;

    /* Outside the job it could outlive the service */
    if(!AssignProcessToJobObject(job, process))
    {
        reason = Failure("it could not be tied to the service");
        TerminateProcess(process, 1);
        ok = false;
    }
    else
    {
        ResumeThread(child.hThread);
    }

    CloseHandle(child.hThread);
    return(ok);
}

void TrapShackPlayerProcess::ReadFrames()
{
    while(true)
    {
        char     magic[4];
        uint16_t key_length = 0;

        if(!ReadAll(from_player, magic, 4) || std::memcmp(magic, MAGIC, 4) != 0 || !ReadAll(from_player, &key_length, 2) || key_length == 0 || key_length > LONGEST_KEY)
        {
            return;
        }

        std::string key(key_length, '\0');
        uint16_t    size[2] = { 0, 0 };

        if(!ReadAll(from_player, &key[0], key_length) || !ReadAll(from_player, size, 4) || size[0] == 0 || size[1] == 0 || size[0] > LARGEST_SIDE || size[1] > LARGEST_SIDE)
        {
            return;
        }

        aio::Frame frame(size[0], size[1]);
        if(!ReadAll(from_player, frame.rgba.data(), (DWORD)frame.rgba.size()))
        {
            return;
        }

        on_frame(key, std::move(frame));
    }
}

bool TrapShackPlayerProcess::Ended() const
{
    return(process != NULL && WaitForSingleObject(process, 0) == WAIT_OBJECT_0);
}

bool TrapShackPlayerProcess::Send(const std::string& line)
{
    DWORD wrote = 0;
    return(WriteFile(to_player, line.data(), (DWORD)line.size(), &wrote, NULL) && wrote == (DWORD)line.size());
}

void TrapShackPlayerProcess::Stop()
{
    if(process == NULL)
    {
        return;
    }

    /* No more input: it finishes by itself */
    Close(to_player);
    if(WaitForSingleObject(process, EXIT_WAIT_MS) != WAIT_OBJECT_0)
    {
        TerminateJobObject(job, 1);
    }

    reader.join();

    Close(from_player);
    Close(process);
    Close(job);
}
