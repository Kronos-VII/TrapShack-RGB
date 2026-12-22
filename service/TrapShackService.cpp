/*---------------------------------------------------------*\
| TrapShackService.cpp                                      |
|                                                           |
|   Install, remove, start and query the TrapShack RGB      |
|   background lighting service (Windows only)              |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackService.h"
#include <cwchar>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <sddl.h>

#include <chrono>
#include <cstdlib>
#include <thread>
#include <nlohmann/json.hpp>

#include "AtomicFile.h"
#include "filesystem.h"

namespace TrapShackService
{

const char*     SERVICE_NAME            = "TrapShackRGB";
const wchar_t*  SERVICE_NAME_W          = L"TrapShackRGB";
const wchar_t*  SERVICE_DISPLAY_NAME_W  = L"TrapShack RGB";

static const wchar_t* SERVICE_DESCRIPTION_W = L"Restores your TrapShack RGB lighting when the PC starts and after sleep.";

/*---------------------------------------------------------*\
| Settings sections that follow the lighting between the    |
| per-user folder and the service folder                    |
\*---------------------------------------------------------*/
static const char* shared_settings_keys[] =
{
    "ProfileManager",
    "Detectors",
    "Drivers",
    "TrapShackPeripherals",
};

/*---------------------------------------------------------*\
| Paths                                                     |
\*---------------------------------------------------------*/
std::wstring GetExePath()
{
    wchar_t path[MAX_PATH * 2] = { 0 };
    DWORD   len                = GetModuleFileNameW(NULL, path, (DWORD)(sizeof(path) / sizeof(path[0])));

    return(std::wstring(path, len));
}

std::wstring GetServiceConfigDir()
{
    filesystem::path exe_path(GetExePath());

    return((exe_path.parent_path() / L"service_config").wstring());
}

std::wstring GetUserConfigDir()
{
    const wchar_t* appdata = _wgetenv(L"APPDATA");

    if(appdata == NULL)
    {
        return(L"");
    }

    return((filesystem::path(appdata) / L"TrapShack RGB").wstring());
}

/*---------------------------------------------------------*\
| Queries                                                   |
\*---------------------------------------------------------*/
State QueryState()
{
    State       state   = STATE_UNKNOWN;
    SC_HANDLE   scm     = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return(STATE_UNKNOWN);
    }

    SC_HANDLE   svc     = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_QUERY_STATUS);

    if(svc == NULL)
    {
        state = (GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST) ? STATE_NOT_INSTALLED : STATE_UNKNOWN;
    }
    else
    {
        SERVICE_STATUS status;

        if(QueryServiceStatus(svc, &status))
        {
            switch(status.dwCurrentState)
            {
                case SERVICE_RUNNING:           state = STATE_RUNNING;  break;
                case SERVICE_START_PENDING:     state = STATE_STARTING; break;
                case SERVICE_CONTINUE_PENDING:  state = STATE_STARTING; break;
                case SERVICE_STOP_PENDING:      state = STATE_STOPPING; break;
                case SERVICE_STOPPED:           state = STATE_STOPPED;  break;
                default:                        state = STATE_UNKNOWN;  break;
            }
        }

        CloseServiceHandle(svc);
    }

    CloseServiceHandle(scm);

    return(state);
}

bool IsInstalled()
{
    State state = QueryState();

    return((state != STATE_NOT_INSTALLED) && (state != STATE_UNKNOWN));
}

bool StartAndWait(unsigned int timeout_ms)
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return(false);
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_START | SERVICE_QUERY_STATUS);

    if(svc == NULL)
    {
        CloseServiceHandle(scm);
        return(false);
    }

    if(!StartServiceW(svc, 0, NULL) && (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING))
    {
        CloseServiceHandle(svc);
        CloseServiceHandle(scm);
        return(false);
    }

    bool            running = false;
    unsigned int    waited  = 0;

    while(waited <= timeout_ms)
    {
        SERVICE_STATUS status;

        if(!QueryServiceStatus(svc, &status))
        {
            break;
        }

        if(status.dwCurrentState == SERVICE_RUNNING)
        {
            running = true;
            break;
        }

        if(status.dwCurrentState == SERVICE_STOPPED)
        {
            break;
        }

        Sleep(200);
        waited += 200;
    }

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    return(running);
}

/*---------------------------------------------------------*\
| Settings / profile copying                                |
\*---------------------------------------------------------*/
static void CopyLightingData(const filesystem::path& from, const filesystem::path& to)
{
    if(from.empty() || to.empty())
    {
        return;
    }

    try
    {
        filesystem::create_directories(to / "profiles");

        /*-------------------------------------------------*\
        | Profiles (the saved looks plus the boot lighting) |
        \*-------------------------------------------------*/
        if(filesystem::exists(from / "profiles"))
        {
            for(const filesystem::directory_entry& entry : filesystem::directory_iterator(from / "profiles"))
            {
                if(entry.path().extension() == ".json")
                {
                    filesystem::copy_file(entry.path(), to / "profiles" / entry.path().filename(), filesystem::copy_options::overwrite_existing);
                }
            }
        }

        /*-------------------------------------------------*\
        | Zone sizes and other per-device configuration     |
        \*-------------------------------------------------*/
        if(filesystem::exists(from / "Configuration.json"))
        {
            filesystem::copy_file(from / "Configuration.json", to / "Configuration.json", filesystem::copy_options::overwrite_existing);
        }

        /*-------------------------------------------------*\
        | Merge the lighting related settings sections      |
        \*-------------------------------------------------*/
        nlohmann::json from_settings;
        nlohmann::json to_settings = nlohmann::json::object();

        if(AtomicFile::ReadJson(from / "TrapShackRGB.json", from_settings) && from_settings.is_object())
        {
            AtomicFile::ReadJson(to / "TrapShackRGB.json", to_settings);

            if(!to_settings.is_object())
            {
                to_settings = nlohmann::json::object();
            }

            for(const char* key : shared_settings_keys)
            {
                if(from_settings.contains(key))
                {
                    to_settings[key] = from_settings[key];
                }
            }

            AtomicFile::WriteJson(to / "TrapShackRGB.json", to_settings);
        }
    }
    catch(...)
    {
        /*-------------------------------------------------*\
        | Copying is best effort, the app saves the boot    |
        | lighting again the next time it applies a look    |
        \*-------------------------------------------------*/
    }
}

void CopyUserDataToService()
{
    CopyLightingData(filesystem::path(GetUserConfigDir()), filesystem::path(GetServiceConfigDir()));
}

void CopyServiceDataToUser()
{
    CopyLightingData(filesystem::path(GetServiceConfigDir()), filesystem::path(GetUserConfigDir()));
}

/*---------------------------------------------------------*\
| Install / Uninstall                                       |
\*---------------------------------------------------------*/
/*---------------------------------------------------------*\
| Self-repair: Windows restarts the service whenever it     |
| crashes or stops with an error, every time (2 s, 5 s,     |
| then 15 s), so lighting and fans come back on their own   |
\*---------------------------------------------------------*/
static void ConfigureRecovery(SC_HANDLE svc)
{
    SC_ACTION actions[3];
    actions[0].Type  = SC_ACTION_RESTART;   actions[0].Delay = 2000;
    actions[1].Type  = SC_ACTION_RESTART;   actions[1].Delay = 5000;
    actions[2].Type  = SC_ACTION_RESTART;   actions[2].Delay = 15000;

    SERVICE_FAILURE_ACTIONSW failure_actions;
    failure_actions.dwResetPeriod   = 3600;
    failure_actions.lpRebootMsg     = NULL;
    failure_actions.lpCommand       = NULL;
    failure_actions.cActions        = 3;
    failure_actions.lpsaActions     = actions;
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS, &failure_actions);

    SERVICE_FAILURE_ACTIONS_FLAG on_error;
    on_error.fFailureActionsOnNonCrashFailures = TRUE;
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS_FLAG, &on_error);
}

void EnsureRecovery()
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return;
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_CHANGE_CONFIG | SERVICE_START | SERVICE_QUERY_CONFIG);

    if(svc != NULL)
    {
        ConfigureRecovery(svc);
        CloseServiceHandle(svc);
    }

    CloseServiceHandle(scm);
}

int Install(bool start_now)
{
    std::wstring    binary  = L"\"" + GetExePath() + L"\"";
    SC_HANDLE       scm     = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT | SC_MANAGER_CREATE_SERVICE);

    if(scm == NULL)
    {
        return((int)GetLastError());
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_ALL_ACCESS);

    if(svc != NULL)
    {
        /*-------------------------------------------------*\
        | Already registered: refresh the path in case the  |
        | app was moved or reinstalled. The service has the |
        | newest settings: bring them to the user folder,   |
        | they are copied back below                        |
        \*-------------------------------------------------*/
        CopyServiceDataToUser();
        ChangeServiceConfigW(svc, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL,
                             binary.c_str(), NULL, NULL, NULL, NULL, NULL, SERVICE_DISPLAY_NAME_W);
    }
    else
    {
        svc = CreateServiceW(scm, SERVICE_NAME_W, SERVICE_DISPLAY_NAME_W, SERVICE_ALL_ACCESS,
                             SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL,
                             binary.c_str(), NULL, NULL, NULL, NULL, NULL);

        if(svc == NULL)
        {
            DWORD error = GetLastError();
            CloseServiceHandle(scm);
            return((int)error);
        }
    }

    /*-----------------------------------------------------*\
    | Description shown in services.msc                     |
    \*-----------------------------------------------------*/
    SERVICE_DESCRIPTIONW description;
    description.lpDescription = (LPWSTR)SERVICE_DESCRIPTION_W;
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_DESCRIPTION, &description);

    /*-----------------------------------------------------*\
    | Start right away at boot (not delayed) so lighting is |
    | restored as early as possible                         |
    \*-----------------------------------------------------*/
    SERVICE_DELAYED_AUTO_START_INFO delayed;
    delayed.fDelayedAutostart = FALSE;
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_DELAYED_AUTO_START_INFO, &delayed);

    ConfigureRecovery(svc);

    /*-----------------------------------------------------*\
    | Allow signed-in users to start and stop the service   |
    | without a UAC prompt (the app restarts it when it     |
    | hands the hardware over)                              |
    \*-----------------------------------------------------*/
    PSECURITY_DESCRIPTOR security = NULL;

    if(ConvertStringSecurityDescriptorToSecurityDescriptorW(
        L"D:(A;;CCLCSWRPWPDTLOCRRC;;;SY)(A;;CCDCLCSWRPWPDTLOCRSDRCWDWO;;;BA)(A;;CCLCSWRPWPLOCRRC;;;IU)(A;;CCLCSWLOCRRC;;;SU)",
        SDDL_REVISION_1, &security, NULL))
    {
        SetServiceObjectSecurity(svc, DACL_SECURITY_INFORMATION, security);
        LocalFree(security);
    }

    /*-----------------------------------------------------*\
    | Bring the user's current lighting and profiles along  |
    \*-----------------------------------------------------*/
    CopyUserDataToService();

    if(start_now)
    {
        StartServiceW(svc, 0, NULL);
    }

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    return(0);
}

/*---------------------------------------------------------*\
| Stop the service and give it time to save and let go of   |
| the hardware. True once its program is gone too           |
\*---------------------------------------------------------*/
static bool StopAndWait(SC_HANDLE svc)
{
    SERVICE_STATUS          status  = {};
    SERVICE_STATUS_PROCESS  running = {};
    DWORD                   size    = 0;
    HANDLE                  process = NULL;

    QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (LPBYTE)&running, sizeof(running), &size);

    if(running.dwProcessId != 0)
    {
        process = OpenProcess(SYNCHRONIZE, FALSE, running.dwProcessId);
    }

    if(QueryServiceStatus(svc, &status) && (status.dwCurrentState != SERVICE_STOPPED))
    {
        ControlService(svc, SERVICE_CONTROL_STOP, &status);

        for(int waited = 0; waited < 20000; waited += 250)
        {
            if(!QueryServiceStatus(svc, &status) || (status.dwCurrentState == SERVICE_STOPPED))
            {
                break;
            }

            Sleep(250);
        }
    }

    bool gone = QueryServiceStatus(svc, &status) && (status.dwCurrentState == SERVICE_STOPPED)
             && (running.dwProcessId == 0 || (process != NULL && WaitForSingleObject(process, 20000) == WAIT_OBJECT_0));

    if(process != NULL)
    {
        CloseHandle(process);
    }

    return(gone);
}

int Stop()
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return((int)GetLastError());
    }

    int       result = 0;
    SC_HANDLE svc    = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_STOP | SERVICE_QUERY_STATUS);

    if(svc != NULL)
    {
        result = StopAndWait(svc) ? 0 : ERROR_SERVICE_REQUEST_TIMEOUT;
        CloseServiceHandle(svc);
    }
    else if(GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST)
    {
        result = (int)GetLastError();
    }

    CloseServiceHandle(scm);

    return(result);
}

int Update()
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return((int)GetLastError());
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_STOP | SERVICE_QUERY_STATUS);

    if(svc != NULL)
    {
        StopAndWait(svc);
        CloseServiceHandle(svc);
    }

    CloseServiceHandle(scm);

    return(Install(false));
}

/*---------------------------------------------------------*\
| Build check                                               |
\*---------------------------------------------------------*/
std::wstring InstalledBinaryPath()
{
    std::wstring path;
    SC_HANDLE    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return(path);
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_QUERY_CONFIG);

    if(svc != NULL)
    {
        DWORD needed = 0;

        QueryServiceConfigW(svc, NULL, 0, &needed);

        if(needed > 0)
        {
            std::vector<unsigned char> buffer(needed);
            QUERY_SERVICE_CONFIGW*     config = (QUERY_SERVICE_CONFIGW*)buffer.data();

            if(QueryServiceConfigW(svc, config, needed, &needed) && (config->lpBinaryPathName != NULL))
            {
                path = config->lpBinaryPathName;
            }
        }

        CloseServiceHandle(svc);
    }

    CloseServiceHandle(scm);

    /*-----------------------------------------------------*\
    | "C:\path\app.exe" --args  ->  C:\path\app.exe         |
    \*-----------------------------------------------------*/
    if(!path.empty() && (path[0] == L'"'))
    {
        std::size_t end = path.find(L'"', 1);
        path = path.substr(1, (end == std::wstring::npos) ? std::wstring::npos : end - 1);
    }

    return(path);
}

/*---------------------------------------------------------*\
| Same build: same size, and the same timestamp or the same |
| bytes (a copy that didn't keep its timestamp is still the |
| same build)                                               |
\*---------------------------------------------------------*/
static bool SameFileContents(const std::wstring& a, const std::wstring& b)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    WIN32_FILE_ATTRIBUTE_DATA fb;

    if(!GetFileAttributesExW(a.c_str(), GetFileExInfoStandard, &fa) || !GetFileAttributesExW(b.c_str(), GetFileExInfoStandard, &fb))
    {
        return(false);
    }

    if((fa.nFileSizeHigh != fb.nFileSizeHigh) || (fa.nFileSizeLow != fb.nFileSizeLow))
    {
        return(false);
    }

    if(CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) == 0)
    {
        return(true);
    }

    HANDLE ha = CreateFileW(a.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    HANDLE hb = CreateFileW(b.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    bool   same = (ha != INVALID_HANDLE_VALUE) && (hb != INVALID_HANDLE_VALUE);

    std::vector<char> ba(1 << 20), bb(1 << 20);

    while(same)
    {
        DWORD ra = 0, rb = 0;
        if(!ReadFile(ha, ba.data(), (DWORD)ba.size(), &ra, NULL) || !ReadFile(hb, bb.data(), (DWORD)bb.size(), &rb, NULL) || ra != rb)
        {
            same = false;
            break;
        }
        if(ra == 0)
        {
            break;
        }
        if(memcmp(ba.data(), bb.data(), ra) != 0)
        {
            same = false;
        }
    }

    if(ha != INVALID_HANDLE_VALUE) CloseHandle(ha);
    if(hb != INVALID_HANDLE_VALUE) CloseHandle(hb);
    return(same);
}

bool IsCurrentBuild()
{
    std::wstring service_path = InstalledBinaryPath();
    std::wstring own_path     = GetExePath();

    if(service_path.empty())
    {
        return(true);
    }

    if(_wcsicmp(service_path.c_str(), own_path.c_str()) == 0)
    {
        return(true);
    }

    /*-----------------------------------------------------*\
    | Another copy of the same build (the installed one)    |
    \*-----------------------------------------------------*/
    return(SameFileContents(service_path, own_path));
}

int Uninstall()
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);

    if(scm == NULL)
    {
        return((int)GetLastError());
    }

    SC_HANDLE svc = OpenServiceW(scm, SERVICE_NAME_W, SERVICE_STOP | SERVICE_QUERY_STATUS | DELETE);

    if(svc == NULL)
    {
        DWORD error = GetLastError();
        CloseServiceHandle(scm);
        return((error == ERROR_SERVICE_DOES_NOT_EXIST) ? 0 : (int)error);
    }

    StopAndWait(svc);

    /*-----------------------------------------------------*\
    | Keep the user's lighting for the app-only mode        |
    \*-----------------------------------------------------*/
    CopyServiceDataToUser();

    int result = 0;

    if(!DeleteService(svc) && (GetLastError() != ERROR_SERVICE_MARKED_FOR_DELETE))
    {
        result = (int)GetLastError();
    }

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);

    return(result);
}

/*---------------------------------------------------------*\
| Elevation helper                                          |
\*---------------------------------------------------------*/
int RunElevated(const std::wstring& arguments)
{
    std::wstring        exe_path = GetExePath();
    SHELLEXECUTEINFOW   info;

    ZeroMemory(&info, sizeof(info));
    info.cbSize         = sizeof(info);
    info.fMask          = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    info.lpVerb         = L"runas";
    info.lpFile         = exe_path.c_str();
    info.lpParameters   = arguments.c_str();
    info.nShow          = SW_HIDE;

    if(!ShellExecuteExW(&info))
    {
        return(-1);
    }

    if(info.hProcess == NULL)
    {
        return(-1);
    }

    WaitForSingleObject(info.hProcess, 120000);

    DWORD exit_code = (DWORD)-1;
    GetExitCodeProcess(info.hProcess, &exit_code);
    CloseHandle(info.hProcess);

    return((int)exit_code);
}

void WaitForProcessExit(unsigned long pid, unsigned int timeout_ms)
{
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);

    if(process != NULL)
    {
        WaitForSingleObject(process, timeout_ms);
        CloseHandle(process);
    }
}

}
