/*---------------------------------------------------------*\
| TrapShackHealth.cpp                                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <mutex>
#include <sstream>
#include <vector>
#include <nlohmann/json.hpp>
#include "DetectionManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "TrapShackHealth.h"
#include "TrapShackService.h"

using json = nlohmann::json;

namespace TrapShackHealth
{

namespace
{
    struct KnownConflict
    {
        const wchar_t*  keyword;    /* matched in service name or display name, lower case */
        const char*     label;
        const char*     vendor;     /* only a conflict when we drive this brand's devices  */
    };

    /*-----------------------------------------------------*\
    | Matched loosely so renamed or versioned services are  |
    | still caught. Each one only fights over its own       |
    | brand's hardware, so it is only flagged when that     |
    | hardware is in this PC.                               |
    |                                                       |
    | Armoury Crate itself is deliberately not listed: it   |
    | runs ASUS AIO screens (Ryujin), fan curves and more,  |
    | and only its Aura lighting service touches lighting.  |
    \*-----------------------------------------------------*/
    const KnownConflict KNOWN_CONFLICTS[] =
    {
        { L"lightingservice",   "ASUS Aura lighting service",   "asus"      },
        { L"mystic",            "MSI Mystic Light",             "msi"       },
        { L"msi center",        "MSI Center",                   "msi"       },
        { L"msi_center",        "MSI Center",                   "msi"       },
        { L"msi.centralserver", "MSI Center",                   "msi"       },
        { L"rgb fusion",        "Gigabyte RGB Fusion",          "gigabyte"  },
        { L"rgbfusion",         "Gigabyte RGB Fusion",          "gigabyte"  },
        { L"polychrome",        "ASRock Polychrome RGB",        "asrock"    },
        { L"icue",              "Corsair iCUE",                 "corsair"   },
        { L"corsairservice",    "Corsair iCUE",                 "corsair"   },
        { L"corsair service",   "Corsair iCUE",                 "corsair"   },
        { L"signalrgb",         "SignalRGB",                    nullptr     },
    };

    std::wstring Lower(std::wstring s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return((wchar_t)towlower(c)); });
        return(s);
    }

    std::string Narrow(const std::wstring& w)
    {
        if(w.empty())
        {
            return(std::string());
        }
        int         size = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
        std::string out(size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], size, NULL, NULL);
        return(out);
    }

    std::wstring Widen(const std::string& s)
    {
        if(s.empty())
        {
            return(std::wstring());
        }
        int          size = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
        std::wstring out(size, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], size);
        return(out);
    }

    /*-----------------------------------------------------*\
    | Running services that use the same SMBus connection   |
    \*-----------------------------------------------------*/
    /*-----------------------------------------------------*\
    | Lower-case vendor names of every device we drive      |
    \*-----------------------------------------------------*/
    std::string DetectedVendors()
    {
        std::string vendors;

        for(RGBController* controller : ResourceManager::get()->GetRGBControllers())
        {
            std::string vendor = controller->GetVendor();
            std::transform(vendor.begin(), vendor.end(), vendor.begin(), [](unsigned char c) { return((char)std::tolower(c)); });
            vendors += vendor + "|";
        }

        return(vendors);
    }

    json FindConflictingServices()
    {
        json        found   = json::array();
        std::string vendors = DetectedVendors();
        SC_HANDLE   scm   = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE);

        if(scm == NULL)
        {
            return(found);
        }

        DWORD bytes_needed = 0, count = 0, resume = 0;
        EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, NULL, 0, &bytes_needed, &count, &resume, NULL);

        std::vector<BYTE> buffer(bytes_needed + 1024);
        resume = 0;

        if(EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buffer.data(), (DWORD)buffer.size(),
                                 &bytes_needed, &count, &resume, NULL))
        {
            ENUM_SERVICE_STATUS_PROCESSW* services = (ENUM_SERVICE_STATUS_PROCESSW*)buffer.data();

            for(DWORD i = 0; i < count; i++)
            {
                std::wstring name    = services[i].lpServiceName;
                std::wstring display = services[i].lpDisplayName ? services[i].lpDisplayName : L"";
                std::wstring haystack = Lower(name + L" " + display);

                /*-----------------------------------------*\
                | Never flag ourselves                      |
                \*-----------------------------------------*/
                if(haystack.find(L"trapshack") != std::wstring::npos)
                {
                    continue;
                }

                for(const KnownConflict& known : KNOWN_CONFLICTS)
                {
                    if((known.vendor != nullptr) && (vendors.find(known.vendor) == std::string::npos))
                    {
                        continue;
                    }

                    if(haystack.find(known.keyword) != std::wstring::npos)
                    {
                        json entry;
                        entry["service"] = Narrow(name);
                        entry["label"]   = known.label;
                        found.push_back(entry);
                        break;
                    }
                }
            }
        }

        CloseServiceHandle(scm);
        return(found);
    }

    bool ProcessRunning(const wchar_t* exe_prefix)
    {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        bool   found    = false;

        if(snapshot == INVALID_HANDLE_VALUE)
        {
            return(false);
        }

        PROCESSENTRY32W entry;
        entry.dwSize = sizeof(entry);
        std::wstring prefix = Lower(exe_prefix);

        for(BOOL ok = Process32FirstW(snapshot, &entry); ok && !found; ok = Process32NextW(snapshot, &entry))
        {
            if(Lower(entry.szExeFile).rfind(prefix, 0) == 0)
            {
                found = true;
            }
        }

        CloseHandle(snapshot);
        return(found);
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

        json state;
        state["smbus_failed"]   = DetectionManager::get()->GetI2CInterfaceFailed();
        state["pawnio"]         = PawnIOInstalled() ? "installed" : "missing";
        state["pawnio_bundled"] = PawnIOBundled();
        state["conflicts"]      = FindConflictingServices();
        state["hwinfo"]         = ProcessRunning(L"hwinfo");

        SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
        if(settings != nullptr)
        {
            settings->SetSettings(SETTINGS_KEY, state);
        }

        if(state["conflicts"].size() > 0)
        {
            LOG_WARNING("[TrapShack Health] Other lighting services are running and share the SMBus: %s", state["conflicts"].dump().c_str());
        }
    }
}

bool PawnIOInstalled()
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if(scm == NULL)
    {
        return(true);   /* cannot tell: do not nag */
    }

    SC_HANDLE service = OpenServiceW(scm, L"PawnIO", SERVICE_QUERY_STATUS);
    bool      found   = (service != NULL);

    if(service != NULL)
    {
        CloseServiceHandle(service);
    }
    CloseServiceHandle(scm);

    return(found);
}

bool PawnIOBundled()
{
    std::wstring exe = TrapShackService::GetExePath();
    std::wstring dir = exe.substr(0, exe.find_last_of(L"\\/"));
    return(GetFileAttributesW((dir + L"\\drivers\\PawnIO_setup.exe").c_str()) != INVALID_FILE_ATTRIBUTES);
}

int InstallPawnIO()
{
    std::wstring exe       = TrapShackService::GetExePath();
    std::wstring dir       = exe.substr(0, exe.find_last_of(L"\\/"));
    std::wstring installer = dir + L"\\drivers\\PawnIO_setup.exe";
    std::wstring command   = L"\"" + installer + L"\" -install -silent";

    STARTUPINFOW        si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);

    std::vector<wchar_t> cmd(command.begin(), command.end());
    cmd.push_back(L'\0');

    if(!CreateProcessW(installer.c_str(), cmd.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, dir.c_str(), &si, &pi))
    {
        return(2);
    }

    WaitForSingleObject(pi.hProcess, 180000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return(PawnIOInstalled() ? 0 : (int)(code ? code : 1));
}

int DisableConflicts(const std::string& service_names_csv)
{
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if(scm == NULL)
    {
        return(1);
    }

    HKEY restore = NULL;
    RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"Software\\TrapShack RGB\\Restore", 0, NULL, 0, KEY_SET_VALUE | KEY_QUERY_VALUE | KEY_WOW64_64KEY, NULL, &restore, NULL);

    std::stringstream  stream(service_names_csv);
    std::string        name;
    int                failures = 0;

    std::vector<std::wstring> programs;

    while(std::getline(stream, name, ','))
    {
        if(name.empty())
        {
            continue;
        }

        /* "proc:<file>.exe": a program to close, done after the services */
        if(name.rfind("proc:", 0) == 0)
        {
            std::wstring exe = Widen(name.substr(5));
            std::transform(exe.begin(), exe.end(), exe.begin(), ::towlower);
            programs.push_back(exe);
            continue;
        }

        /*-------------------------------------------------*\
        | ASUS software does not survive having its         |
        | services set to manual: those are only stopped,   |
        | and come back with the next restart               |
        \*-------------------------------------------------*/
        std::wstring wname   = Widen(name);
        const bool   asus    = _wcsicmp(wname.c_str(), L"ArmouryCrateService") == 0 || _wcsicmp(wname.c_str(), L"ROG Live Service") == 0
                            || _wcsicmp(wname.c_str(), L"LightingService") == 0;
        SC_HANDLE    service = OpenServiceW(scm, wname.c_str(), SERVICE_STOP | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG | SERVICE_CHANGE_CONFIG);

        if(service == NULL)
        {
            failures++;
            continue;
        }

        /*-------------------------------------------------*\
        | Remember how it started, in the same place the    |
        | uninstaller restores L-Connect 3 from             |
        \*-------------------------------------------------*/
        DWORD needed = 0;
        QueryServiceConfigW(service, NULL, 0, &needed);
        std::vector<BYTE> config_buffer(needed + 64);
        QUERY_SERVICE_CONFIGW* config = (QUERY_SERVICE_CONFIGW*)config_buffer.data();

        if(QueryServiceConfigW(service, config, (DWORD)config_buffer.size(), &needed) && restore != NULL && !asus)
        {
            std::wstring value_name = L"Service|" + wname;
            std::wstring value_data = std::to_wstring(config->dwStartType);

            if(RegQueryValueExW(restore, value_name.c_str(), NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            {
                RegSetValueExW(restore, value_name.c_str(), 0, REG_SZ, (const BYTE*)value_data.c_str(),
                               (DWORD)((value_data.size() + 1) * sizeof(wchar_t)));
            }
        }

        if(!asus && !ChangeServiceConfigW(service, SERVICE_NO_CHANGE, SERVICE_DEMAND_START, SERVICE_NO_CHANGE,
                                 NULL, NULL, NULL, NULL, NULL, NULL, NULL))
        {
            failures++;
        }

        SERVICE_STATUS status;
        ControlService(service, SERVICE_CONTROL_STOP, &status);

        for(int wait = 0; wait < 40; wait++)
        {
            if(!QueryServiceStatus(service, &status) || status.dwCurrentState == SERVICE_STOPPED)
            {
                break;
            }
            Sleep(250);
        }

        CloseServiceHandle(service);
    }

    if(restore != NULL)
    {
        RegCloseKey(restore);
    }
    CloseServiceHandle(scm);

    /*-----------------------------------------------------*\
    | Close the programs (tray apps and the like). Never    |
    | anything of ours                                      |
    \*-----------------------------------------------------*/
    if(!programs.empty())
    {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if(snapshot != INVALID_HANDLE_VALUE)
        {
            PROCESSENTRY32W entry;
            entry.dwSize = sizeof(entry);
            for(BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry))
            {
                std::wstring exe(entry.szExeFile);
                std::transform(exe.begin(), exe.end(), exe.begin(), ::towlower);
                if(exe.find(L"trapshack") != std::wstring::npos) continue;
                if(std::find(programs.begin(), programs.end(), exe) == programs.end()) continue;

                HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, entry.th32ProcessID);
                if(process == NULL || !TerminateProcess(process, 0))
                {
                    failures++;
                }
                if(process != NULL)
                {
                    WaitForSingleObject(process, 3000);
                    CloseHandle(process);
                }
            }
            CloseHandle(snapshot);
        }
    }

    return(failures == 0 ? 0 : 1);
}

void Start()
{
    static std::once_flag once;
    std::call_once(once, []()
    {
        DetectionManager::get()->RegisterDetectionCallback(DetectionChanged, nullptr);
    });
}

}
