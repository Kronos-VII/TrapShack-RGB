/*---------------------------------------------------------*\
| ArmouryPrograms.cpp                                       |
|                                                           |
|   Which services and programs: killryujin (MIT, see       |
|   NOTICE.md).                                             |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "ArmouryPrograms.h"

#include <tlhelp32.h>

#include <fstream>
#include <functional>
#include <iterator>
#include <vector>

namespace aio
{

namespace
{
    const wchar_t* const CHECKER    = L"ROG Live Service";      /* asks ASUS for new versions, once a day */
    const wchar_t* const SERVICES[] = { L"ArmouryCrateService", CHECKER };

    const wchar_t* const PROGRAMS[] =
    {
        L"ArmouryCrate.exe", L"ArmouryCrate.UserSessionHelper.exe", L"ArmouryHtmlDebugServer.exe",
        L"ArmourySocketServer.exe", L"ArmourySwAgent.exe", L"asus_framework.exe",
    };

    const int   STOP_TRIES = 40;
    const DWORD STOP_PAUSE = 250;   /* ms */

    bool Any(const wchar_t*)            { return(true); }
    bool IsChecker(const wchar_t* name) { return(name == CHECKER); }
    bool IsOther(const wchar_t* name)   { return(name != CHECKER); }

    /* Every wanted one of its services there is. False from the function ends it */
    void EachService(bool (*wanted)(const wchar_t*), DWORD access, const std::function<bool(SC_HANDLE)>& visit)
    {
        SC_HANDLE manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
        if(manager == NULL)
        {
            return;
        }

        bool more = true;
        for(const wchar_t* name : SERVICES)
        {
            SC_HANDLE service = more && wanted(name) ? OpenServiceW(manager, name, access) : NULL;
            if(service != NULL)
            {
                more = visit(service);
                CloseServiceHandle(service);
            }
        }
        CloseServiceHandle(manager);
    }

    /* The process ids of every one of its programs that runs */
    std::vector<DWORD> Programs()
    {
        std::vector<DWORD> found;
        HANDLE             snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

        if(snapshot == INVALID_HANDLE_VALUE)
        {
            return(found);
        }

        PROCESSENTRY32W entry;
        entry.dwSize = sizeof(entry);
        for(BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
        {
            for(const wchar_t* name : PROGRAMS)
            {
                if(_wcsicmp(entry.szExeFile, name) == 0)
                {
                    found.push_back(entry.th32ProcessID);
                }
            }
        }
        CloseHandle(snapshot);
        return(found);
    }

    bool Stopped(SC_HANDLE service)
    {
        SERVICE_STATUS status;
        return(!QueryServiceStatus(service, &status) || status.dwCurrentState == SERVICE_STOPPED);
    }

    bool StartsWithWindows(SC_HANDLE service)
    {
        DWORD needed = 0;
        QueryServiceConfigW(service, NULL, 0, &needed);

        std::vector<BYTE>      buffer(needed);
        QUERY_SERVICE_CONFIGW* config = (QUERY_SERVICE_CONFIGW*)buffer.data();
        return(needed >= sizeof(*config) && QueryServiceConfigW(service, config, needed, &needed) && config->dwStartType == SERVICE_AUTO_START);
    }

    void StartServices(bool (*wanted)(const wchar_t*))
    {
        EachService(wanted, SERVICE_START | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG, [](SC_HANDLE service)
        {
            if(Stopped(service) && StartsWithWindows(service))
            {
                StartServiceW(service, 0, NULL);
            }
            return(true);
        });
    }
}

bool ArmouryPrograms::Running(bool spare_checker)
{
    bool running = !Programs().empty();

    if(!running)
    {
        EachService(spare_checker ? IsOther : Any, SERVICE_QUERY_STATUS, [&](SC_HANDLE service)
        {
            running = !Stopped(service);
            return(!running);
        });
    }
    return(running);
}

void ArmouryPrograms::Stop(bool spare_checker)
{
    /*-----------------------------------------------------*\
    | Its services first, or they start the programs again. |
    | Asked, not ended: Windows restarts one that is ended  |
    \*-----------------------------------------------------*/
    EachService(spare_checker ? IsOther : Any, SERVICE_STOP | SERVICE_QUERY_STATUS, [&](SC_HANDLE service)
    {
        SERVICE_STATUS status;
        ControlService(service, SERVICE_CONTROL_STOP, &status);

        for(int i = 0; i < STOP_TRIES && !Stopped(service); i++)
        {
            if(WaitForSingleObject(stop_event, STOP_PAUSE) == WAIT_OBJECT_0)
            {
                return(false);
            }
        }
        return(true);
    });

    for(DWORD id : Programs())
    {
        HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, id);
        if(process != NULL)
        {
            TerminateProcess(process, 0);
            CloseHandle(process);
        }
    }
}

void ArmouryPrograms::Start()           { StartServices(Any); }
void ArmouryPrograms::StartChecker()    { StartServices(IsChecker); }

std::string ArmouryPrograms::LastAsked()
{
    wchar_t path[MAX_PATH] = L"";
    if(ExpandEnvironmentStringsW(L"%ProgramData%\\ASUS\\ROG Live Service\\dataconfiglist.ini", path, MAX_PATH) == 0)
    {
        return("");
    }

    std::ifstream file(path, std::ios::binary);
    return(AskedIn(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>())));
}

}
