/*---------------------------------------------------------*\
| main_Windows.cpp                                          |
|                                                           |
|   Entry point for the TrapShack RGB application on Windows |
|   Differentiate between service and application startup   |
|   Housekeeping for Windows service management             |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <windows.h>
#include <thread>

#include <QApplication>

#include "cli.h"
#include "startup.h"
#include "LogManager.h"
#include "NetworkServer.h"
#include "DetectionManager.h"
#include "ResourceManager.h"
#include "ProfileManager.h"
#include "StringUtils.h"
#include "TrapShackService.h"
#include "TrapShackFanHost.h"
#include "TrapShackFanBridge.h"
#include "TrapShackCoolers.h"
#include "TrapShackScreenPlayer.h"
#include <psapi.h>
#include "TrapShackHealth.h"
#include "TrapShackDeviceUpdate.h"
#include "TrapShackWindow.h"

using namespace std::chrono_literals;

static int common_main(int argc, char* argv[]);

static void WINAPI ServiceMain(DWORD dwArgc, LPTSTR *lpszArgv);
static void ReportServiceStatus(DWORD dwCurrentState, DWORD dwWin32ExitCode, DWORD dwWaitHint);

static char                  service_name[]             = "TrapShackRGB";
static SERVICE_TABLE_ENTRY   service_dispatch_table[]   = { { service_name, ServiceMain }, { NULL, NULL } };
static DWORD                 service_checkpoint         = 1;
static SERVICE_STATUS_HANDLE service_status_handle;
static SERVICE_STATUS        service_status;

static bool                  started_as_service;
static volatile bool         service_stop_requested;
static std::atomic<bool>     service_pc_off(false);          /* Windows shuts down, not only the service */
static std::mutex            service_stop_mutex;
static std::condition_variable service_stop_cv;
static bool                  have_console;

static std::mutex            service_status_mutex;

/*---------------------------------------------------------*\
| Detection progress goes from 0 to 100 twice, passing an   |
| estimate based on that confuses the service manager       |
\*---------------------------------------------------------*/
static int                   detection_pass;
static unsigned int          lastpercent                = 101;

/*---------------------------------------------------------*\
| ServiceResourceManagerCallback                            |
|                                                           |
|   Report detection progress when running as a service     |
\*---------------------------------------------------------*/
static void ServiceResourceManagerCallback(void *, unsigned int update_reason)
{
    switch(update_reason)
    {
        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_PROGRESS_CHANGED:
            {
                unsigned int percent = ResourceManager::get()->GetDetectionPercent();
                unsigned int estimate;

                percent = std::clamp(percent, 0u, 100u);

                if(lastpercent > percent)
                {
                    detection_pass += 1;
                }

                lastpercent = percent;

                switch(detection_pass)
                {
                    case 0:
                        percent = 0;
                        break;
                    case 1:
                        percent = percent * 4 / 5;
                        break;
                    case 2:
                        percent = percent / 5 + 80;
                        break;
                    default:
                        percent = 100;
                        break;
                }

                estimate = (100 - percent) / 5 + 10;

                ReportServiceStatus(SERVICE_START_PENDING, NO_ERROR, estimate * 1000);
            }
            break;
    }
}

/*---------------------------------------------------------*\
| ReportServiceStatus                                       |
|                                                           |
|   As of writing this (24H2) there are 7 possible service  |
|   states:                                                 |
|       SERVICE_START_PENDING, SERVICE_RUNNING,             |
|       SERVICE_STOP_PENDING, SERVICE_STOPPED,              |
|       SERVICE_PAUSE_PENDING, SERVICE_PAUSED,              |
|       SERVICE_CONTINUE_PENDING                            |
|                                                           |
|   We don't accept pause requests, so only start_pending   |
|   through stopped are possible.                           |
|                                                           |
|   Control requests can arrive asynchronously so we take   |
|   some precautions here not to report an out of order     |
|   status.                                                 |
\*---------------------------------------------------------*/
static void ReportServiceStatus(DWORD dwCurrentState, DWORD dwWin32ExitCode, DWORD dwWaitHint)
{
    static DWORD last_state = SERVICE_START_PENDING;

    LOG_TRACE("ReportServiceStatus(%lu, %lu, %lu), PID %lu Thread %lu", dwCurrentState, dwWin32ExitCode, dwWaitHint, GetCurrentProcessId(), GetCurrentThreadId());

    service_status_mutex.lock();

    switch(last_state)
    {
        case SERVICE_RUNNING:
            /*---------------------------------------------*\
            | Don't go back to SERVICE_START_PENDING        |
            \*---------------------------------------------*/
            if(dwCurrentState == SERVICE_START_PENDING)
            {
                service_status_mutex.unlock();
                return;
            }
            break;

        case SERVICE_STOP_PENDING:
            /*---------------------------------------------*\
            | Don't go back to starting or running          |
            \*---------------------------------------------*/
            if((dwCurrentState != SERVICE_STOP_PENDING) && (dwCurrentState != SERVICE_STOPPED))
            {
                service_status_mutex.unlock();
                return;
            }
            break;

        case SERVICE_STOPPED:
            /*---------------------------------------------*\
            | Don't call SetServiceStatus anymore after     |
            | SERVICE_STOPPED has been reported             |
            \*---------------------------------------------*/
            service_status_mutex.unlock();
            return;
    }

    switch(dwCurrentState)
    {
        case SERVICE_START_PENDING:
        case SERVICE_STOP_PENDING:
            service_status.dwControlsAccepted = 0;
            service_status.dwCheckPoint = service_checkpoint;
            service_checkpoint += 1;
            break;

        case SERVICE_RUNNING:
        case SERVICE_STOPPED:
            service_status.dwCheckPoint = 0;
            service_status.dwControlsAccepted =
                SERVICE_ACCEPT_POWEREVENT   |
                SERVICE_ACCEPT_SESSIONCHANGE|
                SERVICE_ACCEPT_STOP         |
                SERVICE_ACCEPT_PRESHUTDOWN;
            break;

        default:
            /*---------------------------------------------*\
            | Shouldn't happen                              |
            \*---------------------------------------------*/
            service_status_mutex.unlock();
            return;
    }

    last_state                      = dwCurrentState;
    service_status.dwCurrentState   = dwCurrentState;
    service_status.dwWin32ExitCode  = dwWin32ExitCode;
    service_status.dwWaitHint       = dwWaitHint;

    SetServiceStatus(service_status_handle, &service_status);

    service_status_mutex.unlock();

    return;
}

/*---------------------------------------------------------*\
| Sleep / resume handling for the background service        |
|                                                           |
|   Many devices lose their lighting while the PC sleeps.   |
|   After resume: re-apply the lighting quickly, scan for   |
|   devices again once USB has settled (many come back as   |
|   new devices), restore on those, then one last pass.     |
\*---------------------------------------------------------*/
static std::atomic<bool>     service_resume_running(false);

static bool ServiceSleepInterruptible(unsigned int ms)
{
    for(unsigned int waited = 0; waited < ms; waited += 100)
    {
        if(service_stop_requested)
        {
            return(false);
        }

        std::this_thread::sleep_for(100ms);
    }

    return(!service_stop_requested);
}

static void ServiceApplyResumeLighting()
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager != NULL)
    {
        if(!profile_manager->LoadAutoProfileResume())
        {
            profile_manager->LoadAutoProfileServiceStartup();
        }
    }
}

/*---------------------------------------------------------*\
| Wait for a device scan to start and finish                |
\*---------------------------------------------------------*/
static bool ServiceWaitForScan()
{
    ResourceManager* resource_manager = ResourceManager::get();

    for(unsigned int waited = 0; waited < 5000 && resource_manager->GetDetectionPercent() >= 100; waited += 100)
    {
        if(!ServiceSleepInterruptible(100)) return(false);
    }

    for(unsigned int waited = 0; waited < 90000 && resource_manager->GetDetectionPercent() < 100; waited += 250)
    {
        if(!ServiceSleepInterruptible(250)) return(false);
    }

    return(!service_stop_requested);
}

static void ServiceResumeThreadFunction()
{
    /*-----------------------------------------------------*\
    | 1. Quick pass for devices that kept their connection  |
    \*-----------------------------------------------------*/
    if(ServiceSleepInterruptible(3000))
    {
        LOG_INFO("[TrapShack] Woke from sleep: restoring lighting");
        ServiceApplyResumeLighting();
    }

    /*-----------------------------------------------------*\
    | 2. USB hubs, receivers and keyboards often come back  |
    |    as new devices after sleep, so the old handles go  |
    |    nowhere. Find everything again once USB settles,   |
    |    then restore the look on the fresh devices.        |
    \*-----------------------------------------------------*/
    if(ServiceSleepInterruptible(5000))
    {
        LOG_INFO("[TrapShack] Woke from sleep: scanning devices again");
        ResourceManager::get()->RescanDevices();

        if(ServiceWaitForScan())
        {
            ServiceApplyResumeLighting();
        }
    }

    /*-----------------------------------------------------*\
    | 3. One last pass for slow devices                     |
    \*-----------------------------------------------------*/
    if(ServiceSleepInterruptible(8000))
    {
        ServiceApplyResumeLighting();
    }

    service_resume_running = false;
}

/*---------------------------------------------------------*\
| Logon / unlock                                            |
|                                                           |
|   Windows Dynamic Lighting (and some vendor apps) take    |
|   motherboards, keyboards and other LampArray devices     |
|   when a user signs in, which wipes the lighting this     |
|   service set at boot. Take them back a few times as the  |
|   desktop settles. Each pass is one profile write.        |
\*---------------------------------------------------------*/
#ifndef WTS_CONSOLE_CONNECT
#define WTS_CONSOLE_CONNECT 0x1
#endif
#ifndef WTS_SESSION_LOGON
#define WTS_SESSION_LOGON   0x5
#endif
#ifndef WTS_SESSION_UNLOCK
#define WTS_SESSION_UNLOCK  0x8
#endif

static std::atomic<bool> service_reclaim_running(false);

static void ServiceReclaimThreadFunction()
{
    /*-----------------------------------------------------*\
    | Vendor apps (Armoury Crate, Control Center, iCUE)     |
    | finish starting up to a minute after sign-in and may  |
    | reset lighting as they do, hence the last pass        |
    \*-----------------------------------------------------*/
    const unsigned int delays_ms[] = { 3000, 7000, 15000, 30000, 30000 };

    for(unsigned int delay : delays_ms)
    {
        if(!ServiceSleepInterruptible(delay))
        {
            break;
        }

        LOG_INFO("[TrapShack] Re-applying lighting after sign-in");
        ServiceApplyResumeLighting();
    }

    service_reclaim_running = false;
}

static void ServiceOnSessionChange(DWORD event_type)
{
    if((event_type == WTS_SESSION_LOGON) || (event_type == WTS_SESSION_UNLOCK) || (event_type == WTS_CONSOLE_CONNECT))
    {
        if(!service_reclaim_running.exchange(true))
        {
            std::thread reclaim_thread(ServiceReclaimThreadFunction);
            reclaim_thread.detach();
        }
    }
}

static void ServiceOnPowerEvent(DWORD event_type)
{
    switch(event_type)
    {
        case PBT_APMSUSPEND:
            TrapShackCoolers::Suspend();
            {
                ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

                if(profile_manager != NULL)
                {
                    profile_manager->LoadAutoProfileSuspend();
                }
            }
            break;

        case PBT_APMRESUMEAUTOMATIC:
            TrapShackCoolers::Resume();
            if(!service_resume_running.exchange(true))
            {
                std::thread resume_thread(ServiceResumeThreadFunction);
                resume_thread.detach();
            }
            break;

        default:
            break;
    }
}

/*---------------------------------------------------------*\
| ServiceControlHandler                                     |
|                                                           |
|   Handler function to register with                       |
|   RegisterServiceControlHandlerEx, to handle service      |
|   control operations (stop/shutdown).                     |
\*---------------------------------------------------------*/
static DWORD WINAPI ServiceControlHandler(DWORD dwControl, DWORD dwEventType, LPVOID lpEventData, LPVOID lpContext)
{
    DWORD retval = NO_ERROR;

    LOG_TRACE("ServiceControlHandler(%lu, %lu, %p, %p) called, PID %lu Thread %lu", dwControl, dwEventType, lpEventData, lpContext, GetCurrentProcessId(), GetCurrentThreadId());

    switch(dwControl)
    {
        /*-------------------------------------------------*\
        | Sleep / resume: re-apply the boot lighting        |
        \*-------------------------------------------------*/
        case SERVICE_CONTROL_POWEREVENT:
            ServiceOnPowerEvent(dwEventType);
            break;

        case SERVICE_CONTROL_SESSIONCHANGE:
            ServiceOnSessionChange(dwEventType);
            break;

        case SERVICE_CONTROL_INTERROGATE:
            /*---------------------------------------------*\
            | Should do nothing but return NO_ERROR         |
            \*---------------------------------------------*/
            break;

        case SERVICE_CONTROL_STOP:
        case SERVICE_CONTROL_PRESHUTDOWN:
            service_pc_off = (dwControl == SERVICE_CONTROL_PRESHUTDOWN);
            ReportServiceStatus(SERVICE_STOP_PENDING, NO_ERROR, 10000);
            service_stop_requested = true;
            service_stop_cv.notify_one();
            break;

        default:
            retval = ERROR_CALL_NOT_IMPLEMENTED;
            break;
    }

    return retval;
}

/*---------------------------------------------------------*\
| LogEvent                                                  |
|                                                           |
|   Log an event to the service log when running as a       |
|   service.  Only used for startup and shutdown events.    |
\*---------------------------------------------------------*/
static void LogEvent(const char *fmt, ...)
{
    va_list args1;
    va_list args2;

    /*-----------------------------------------------------*\
    | Handle variable arguments                             |
    \*-----------------------------------------------------*/
    va_start(args1, fmt);
    va_copy(args2, args1);

    /*-----------------------------------------------------*\
    | Determine string length and allocate buffer           |
    \*-----------------------------------------------------*/
    int     len = vsnprintf(NULL, 0, fmt, args1);
    char *  buf = (char *)malloc(len + 1);

    /*-----------------------------------------------------*\
    | Fill the string buffer                                |
    \*-----------------------------------------------------*/
    va_end(args1);
    vsnprintf(buf, len + 1, fmt, args2);
    va_end(args2);

    /*-----------------------------------------------------*\
    | If we somehow ended up here with a working console    |
    | then just print it                                    |
    \*-----------------------------------------------------*/
    if(have_console)
    {
        printf("%s\n", buf);
        free(buf);
        return;
    }

    /*-----------------------------------------------------*\
    | Otherwise, register event source with our service     |
    | name and report event to the event log                |
    \*-----------------------------------------------------*/
    HANDLE event_source = RegisterEventSource(NULL, service_name);

    if(event_source)
    {
        LPCSTR strings[2] = { service_name, buf };
        ReportEvent(
            event_source,
            EVENTLOG_ERROR_TYPE,
            0,
            1, // error #
            NULL,
            2,
            0,
            strings,
            NULL);
        DeregisterEventSource(event_source);
    }
    else
    {
        /*-------------------------------------------------*\
        | No console, no logmanager, no eventlog, no more   |
        | ideas. Sometimes it's OK to give up.              |
        \*-------------------------------------------------*/
    }

    /*-----------------------------------------------------*\
    | Free the buffer                                       |
    \*-----------------------------------------------------*/
    free(buf);
}

/*---------------------------------------------------------*\
| LogError                                                  |
|                                                           |
|   Log an error event when running as a service            |
\*---------------------------------------------------------*/
static void LogError(const char *fn, DWORD lasterror)
{
    std::string message = std::system_category().message(lasterror);
    LogEvent("%s failed with error code %lu \"%s\"", fn, lasterror, message.c_str());
}

/*---------------------------------------------------------*\
| ServiceMain                                               |
|                                                           |
|   Figures out whether we are started as a service, calls  |
|   common_main one way or another.                         |
\*---------------------------------------------------------*/
static void WINAPI ServiceMain(DWORD dwArgc, LPTSTR *lpszArgv)
{
    /*-----------------------------------------------------*\
    | Initialize service status                             |
    \*-----------------------------------------------------*/
    service_status.dwServiceType                = SERVICE_WIN32_OWN_PROCESS;
    service_status.dwServiceSpecificExitCode    = 0;

    started_as_service                          = true;
    service_status_handle                       = RegisterServiceCtrlHandlerEx(service_name, ServiceControlHandler, NULL);

    /*-----------------------------------------------------*\
    | Exit if service status handle is invalid              |
    \*-----------------------------------------------------*/
    if(service_status_handle == 0)
    {
        LogError("RegisterServiceCtrlHandlerEx", GetLastError());
        return;
    }

    /*-----------------------------------------------------*\
    | Report service status start pending                   |
    \*-----------------------------------------------------*/
    ReportServiceStatus(SERVICE_START_PENDING, NO_ERROR, 30000);

    /*-----------------------------------------------------*\
    | Perform common main processing                        |
    \*-----------------------------------------------------*/
    int exitval = common_main(dwArgc, lpszArgv);

    /*-----------------------------------------------------*\
    | Log if exit was unsuccessful                          |
    \*-----------------------------------------------------*/
    if(exitval != EXIT_SUCCESS)
    {
        LogEvent("TrapShack RGB finishing with exit code %d", exitval);
    }

    /*-----------------------------------------------------*\
    | Report service status stopped                         |
    \*-----------------------------------------------------*/
    ReportServiceStatus(SERVICE_STOPPED, NO_ERROR, 0);
}

/*---------------------------------------------------------*\
| main                                                      |
|                                                           |
|   Entry point, checks if started as a service and then    |
|   calls the common main processing                        |
\*---------------------------------------------------------*/
int main(int argc, char* argv[])
{
    /*-----------------------------------------------------*    | The screen player the service starts for live faces   |
    | and GIFs: nothing else of the app runs in it          |
    \*-----------------------------------------------------*/
    if((argc == 2) && (std::string(argv[1]) == "--screen-player"))
    {
        return(TrapShackScreenPlayer::Run(argc, argv));
    }

    started_as_service = false;

    /*-----------------------------------------------------*\
    | This will call ServiceMain() if we are started as a   |
    | service                                               |
    \*-----------------------------------------------------*/
    bool sscd = StartServiceCtrlDispatcher(service_dispatch_table);

    /*-----------------------------------------------------*\
    | ... returns a specific error code otherwise           |
    \*-----------------------------------------------------*/
    DWORD lasterror = GetLastError();

    if(sscd)
    {
        if(started_as_service)
        {
            /*---------------------------------------------*\
            | StartServiceCtrlDispatcher reported success,  |
            | ServiceMain was reached. Don't log anything,  |
            | it's the normal exit path when a service is   |
            | stopped.                                      |
            \*---------------------------------------------*/
            return EXIT_SUCCESS;
        }
        else
        {
            /*---------------------------------------------*\
            | Should not happen                             |
            \*---------------------------------------------*/
            LogEvent("StartServiceCtrlDispatcher returned true, but ServiceMain has not been reached.");
            return EXIT_FAILURE;
        }
    }

    /*-----------------------------------------------------*\
    | StartServiceCtrlDispatcher reported failure.          |
    | First, check that the error isn't the one returned    |
    | when it's called from an app                          |
    \*-----------------------------------------------------*/
    if(lasterror != ERROR_FAILED_SERVICE_CONTROLLER_CONNECT)
    {
        LogError("StartServiceCtrlDispatcher", lasterror);
        return EXIT_FAILURE;
    }

    /*-----------------------------------------------------*\
    | Now we are quite sure we are not started as a service |
    \*-----------------------------------------------------*/
    if(started_as_service)
    {
        /*-------------------------------------------------*\
        | ... so this should not happen                     |
        \*-------------------------------------------------*/
        LogEvent("StartServiceCtrlDispatcher returned false, but ServiceMain has been reached.");
        return EXIT_FAILURE;
    }

    /*-----------------------------------------------------*\
    | Code that needs to be run at startup when we are      |
    | started as an app and not as a service goes here.     |
    \*-----------------------------------------------------*/

    /*-----------------------------------------------------*\
    | TrapShack RGB service management switches.  These run |
    | without any user interface and exit straight away.    |
    |   --service-install           (admin) install + start |
    |   --service-install-nostart   (admin) install only    |
    |   --service-uninstall         (admin) stop + remove   |
    |   --service-stop              (admin) stop only        |
    |   --service-update            (admin) stop + re-point |
    |                               the service at this exe |
    |   --install-pawnio            (admin) install driver  |
    |   --disable-conflicts <a,b>   (admin) turn off other  |
    |                               lighting services       |
    |   --service-handoff <pid>     wait for the old window |
    |                               to close, start the     |
    |                               service, then open the  |
    |                               app connected to it     |
    |   --wait-pid <pid>            wait for the old window |
    |                               to close, then open     |
    |   --device-update <pid>       wait for the old window |
    |                               to close, then guide    |
    |                               through an update of a  |
    |                               device's firmware       |
    \*-----------------------------------------------------*/
    std::vector<char*> filtered_args;

    filtered_args.push_back(argv[0]);

    for(int arg_idx = 1; arg_idx < argc; arg_idx++)
    {
        std::string arg = argv[arg_idx];

        if(arg == "--service-install")
        {
            return(TrapShackService::Install(true));
        }
        else if(arg == "--service-install-nostart")
        {
            return(TrapShackService::Install(false));
        }
        else if(arg == "--service-uninstall")
        {
            return(TrapShackService::Uninstall());
        }
        else if(arg == "--service-stop")
        {
            return(TrapShackService::Stop());
        }
        else if(arg == "--device-update")
        {
            return(TrapShackDeviceUpdate::Run(argc, argv, ((arg_idx + 1) < argc) ? strtoul(argv[arg_idx + 1], NULL, 10) : 0));
        }
        else if(arg == "--service-update")
        {
            return(TrapShackService::Update());
        }
        else if(arg == "--install-pawnio")
        {
            return(TrapShackHealth::InstallPawnIO());
        }
        else if(arg == "--disable-conflicts")
        {
            return(TrapShackHealth::DisableConflicts(((arg_idx + 1) < argc) ? std::string(argv[arg_idx + 1]) : std::string()));
        }
        else if((arg == "--service-handoff") || (arg == "--wait-pid"))
        {
            unsigned long old_pid = 0;

            if((arg_idx + 1) < argc)
            {
                old_pid = strtoul(argv[arg_idx + 1], NULL, 10);
                arg_idx++;
            }

            if(old_pid != 0)
            {
                TrapShackService::WaitForProcessExit(old_pid, 15000);
            }

            if(arg == "--service-handoff")
            {
                TrapShackService::StartAndWait(60000);
            }
        }
        else
        {
            filtered_args.push_back(argv[arg_idx]);
        }
    }

    filtered_args.push_back(NULL);

    argc = (int)filtered_args.size() - 1;
    argv = filtered_args.data();

    /*-----------------------------------------------------*\
    | A device's firmware is being updated: stay off the    |
    | hardware, however the app was started                 |
    \*-----------------------------------------------------*/
    if(TrapShackDeviceUpdate::Waiting())
    {
        return(TrapShackDeviceUpdate::Run(argc, argv, 0));
    }

    /*-----------------------------------------------------*\
    | Only one TrapShack RGB window at a time.  If it is |
    | already running (maybe hidden in the tray), bring it  |
    | to the front instead of starting a second copy that   |
    | would talk to the same hardware.                      |
    \*-----------------------------------------------------*/
    bool gui_launch = true;

    for(int arg_idx = 1; arg_idx < argc; arg_idx++)
    {
        std::string arg = argv[arg_idx];

        if((arg != "--startminimized") && (arg != "--gui"))
        {
            gui_launch = false;
        }
    }

    if(gui_launch && TrapShackWindow::ActivateExistingInstance())
    {
        return(EXIT_SUCCESS);
    }

    /*-----------------------------------------------------*\
    | Attach console output                                 |
    \*-----------------------------------------------------*/
    if(AttachConsole(ATTACH_PARENT_PROCESS))
    {
        /*-------------------------------------------------*\
        | We are running under some terminal context;       |
        | otherwise leave the GUI and CRT alone             |
        \*-------------------------------------------------*/
        freopen("CONIN$",  "r", stdin);
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
        have_console = true;
    }

    return common_main(argc, argv);
}

/*---------------------------------------------------------*\
| InitializeTimerResolutionThreadFunction (Win32)           |
|                                                           |
|   On Windows, the default timer resolution is 15.6ms.     |
|   For higher accuracy delays, the timer resolution should |
|   be set to a shorter interval.  The shortest interval    |
|   that can be set is 0.5ms.                               |
\*---------------------------------------------------------*/
void InitializeTimerResolutionThreadFunction()
{
    /*-----------------------------------------------------*\
    | NtSetTimerResolution function pointer type            |
    \*-----------------------------------------------------*/
    typedef unsigned int NTSTATUS;
    typedef NTSTATUS (*NTSETTIMERRESOLUTION)(ULONG DesiredResolution, BOOLEAN SetResolution, PULONG CurrentResolution);

    /*-----------------------------------------------------*\
    | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION = 4, |
    | isn't defined in Win10 headers                        |
    \*-----------------------------------------------------*/
    PROCESS_POWER_THROTTLING_STATE PowerThrottlingState { PROCESS_POWER_THROTTLING_CURRENT_VERSION, 4, 0 };

    ULONG                CurrentResolution;
    HMODULE              NtDllHandle;
    NTSETTIMERRESOLUTION NtSetTimerResolution;

    /*-----------------------------------------------------*\
    | Load ntdll.dll and get pointer to NtSetTimerResolution|
    \*-----------------------------------------------------*/
    NtDllHandle             = LoadLibrary("ntdll.dll");
    NtSetTimerResolution    = (NTSETTIMERRESOLUTION)GetProcAddress(NtDllHandle, "NtSetTimerResolution");

    /*-----------------------------------------------------*\
    | Windows 11 requires                                   |
    | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION      |
    \*-----------------------------------------------------*/
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &PowerThrottlingState, sizeof(PowerThrottlingState));

    /*-----------------------------------------------------*\
    | Call NtSetTimerResolution to set timer resolution to  |
    | 0.5ms every 500ms                                     |
    \*-----------------------------------------------------*/
    while(1)
    {
        NtSetTimerResolution(5000, TRUE, &CurrentResolution);

        std::this_thread::sleep_for(500ms);
    }
}

/*---------------------------------------------------------*\
| WaitWhileServerOnline                                     |
|                                                           |
|   Wait while NetworkServer is online and return only when |
|   it has shut down                                        |
\*---------------------------------------------------------*/
static void WaitWhileServerOnline(NetworkServer* srv)
{
    std::unique_lock<std::mutex> lock(service_stop_mutex);
    while(srv->GetOnline())
    {
        if(service_stop_requested)
        {
            srv->StopServer();
            break;
        }
        service_stop_cv.wait_for(lock, 1s);
    };
}

/*---------------------------------------------------------*\
| common_main                                               |
|                                                           |
|   Common entry functionality after determining whether we |
|   were started as a service or not.                       |
\*---------------------------------------------------------*/
static int common_main(int argc, char* argv[])
{
    unsigned int ret_flags;

    if(started_as_service)
    {
        /*-------------------------------------------------*\
        | Passing command line arguments to a service is    |
        | difficult, can cause all kinds of trouble and     |
        | doesn't have a way to warn about them             |
        \*-------------------------------------------------*/
        ret_flags = RET_FLAG_START_SERVER | RET_FLAG_NO_AUTO_CONNECT;

        /*-------------------------------------------------*\
        | Get the path to the executable and create a       |
        | directory called service_config there, use this   |
        | as the service's configuration directory          |
        \*-------------------------------------------------*/
        WCHAR exe_path_wchar[MAX_PATH];
        GetModuleFileNameW(NULL, exe_path_wchar, MAX_PATH);

        std::string exe_path_string = StringUtils::wstring_to_string(std::wstring(exe_path_wchar));

        filesystem::path exe_path(exe_path_string);
        filesystem::path config_path = exe_path.remove_filename() / filesystem::u8path("service_config");

        filesystem::create_directories(config_path);

        ResourceManager::get()->SetConfigurationDirectory(config_path);

        /*-------------------------------------------------*\
        | Quicker, lighter start: skip detectors that found |
        | nothing last time (see DetectionManager)          |
        \*-------------------------------------------------*/
        DetectionManager::get()->SetLeanStartup(true);
    }
    else
    {
        /*-------------------------------------------------*\
        | Perform CLI pre-detection processing to get       |
        | return flags                                      |
        \*-------------------------------------------------*/
        ret_flags = cli_pre_detection(argc, argv);
    }

    /*-----------------------------------------------------*\
    | Start timer resolution correction thread              |
    \*-----------------------------------------------------*/
    std::thread * InitializeTimerResolutionThread;
    InitializeTimerResolutionThread = new std::thread(InitializeTimerResolutionThreadFunction);
    InitializeTimerResolutionThread->detach();

    /*-----------------------------------------------------*\
    | Initialize ResourceManager                            |
    \*-----------------------------------------------------*/
    ResourceManager::get()->Initialize(
        !(ret_flags & RET_FLAG_NO_AUTO_CONNECT),
        !(ret_flags & RET_FLAG_NO_DETECT),
        ret_flags & RET_FLAG_START_SERVER,
        ret_flags & RET_FLAG_CLI_POST_DETECTION,
        ret_flags & RET_FLAG_START_GUI);

    /*-----------------------------------------------------*\
    | If running as a service, register the service startup |
    | progress callback with ResourceManager to report      |
    | startup progress based on detection progress.         |
    \*-----------------------------------------------------*/
    if(started_as_service)
    {
        ResourceManager::get()->RegisterResourceManagerCallback(ServiceResourceManagerCallback, NULL);
    }

    /*-----------------------------------------------------*\
    | Perform application startup and run the application.  |
    | This call returns only when the GUI application is    |
    | closing or if not running the GUI.                    |
    \*-----------------------------------------------------*/
    int exitval = startup(argc, argv, ret_flags);

    /*-----------------------------------------------------*\
    | If running as a service, unregister the service       |
    | startup progress callback when shutting down.         |
    \*-----------------------------------------------------*/
    if(started_as_service)
    {
        ResourceManager::get()->UnregisterResourceManagerCallback(ServiceResourceManagerCallback, NULL);
    }

    /*-----------------------------------------------------*\
    | If started in headless server mode, wait until server |
    | shuts down before closing application.                |
    \*-----------------------------------------------------*/
    if((ret_flags & RET_FLAG_START_SERVER) && !(ret_flags & RET_FLAG_START_GUI))
    {
        NetworkServer* server = ResourceManager::get()->GetServer();
        if(server && server->GetOnline())
        {
            if(started_as_service)
            {
                ReportServiceStatus(SERVICE_RUNNING, NO_ERROR, 0);

                /*-----------------------------------------*\
                | Existing installs get self-repair too     |
                \*-----------------------------------------*/
                TrapShackService::EnsureRecovery();

                /*-----------------------------------------*\
                | Stay out of the way of games: run below   |
                | normal priority, and once the boot        |
                | lighting is applied hand back the start-  |
                | up memory so the service idles small      |
                \*-----------------------------------------*/
                SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);

                std::thread trim_thread([]()
                {
                    ResourceManager::get()->WaitForDetection();

                    /*-------------------------------------*\
                    | Once after start-up, then every few   |
                    | minutes: memory only touched during   |
                    | detection, an app session or a fan    |
                    | upload goes back to Windows, so the   |
                    | service idles small                   |
                    \*-------------------------------------*/
                    unsigned int wait   = 8000;
                    unsigned int rounds = 0;
                    while(ServiceSleepInterruptible(wait))
                    {
                        PROCESS_MEMORY_COUNTERS_EX before = {}, after = {};
                        before.cb = after.cb = sizeof(PROCESS_MEMORY_COUNTERS_EX);
                        K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&before, sizeof(before));
                        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
                        K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&after, sizeof(after));

                        /* Now and then, how big the service is, for the log */
                        if((rounds++ % 6) == 0)
                        {
                            LOG_INFO("[TrapShack Service] Memory: %u MB in use, working set %u MB (was %u MB)",
                                     (unsigned int)(after.PrivateUsage >> 20), (unsigned int)(after.WorkingSetSize >> 20), (unsigned int)(before.WorkingSetSize >> 20));
                        }
                        wait = 5 * 60 * 1000;
                    }
                });
                trim_thread.detach();

                /*-----------------------------------------*\
                | TrapShack Fan Control runs alongside the  |
                | lighting, with the app closed too         |
                \*-----------------------------------------*/
                TrapShackFanBridge::Start();
                TrapShackFanHost::Start(ResourceManager::get()->GetConfigurationDirectory().wstring());
                TrapShackCoolers::Start(ResourceManager::get()->GetConfigurationDirectory().wstring());
            }
            WaitWhileServerOnline(server);

            /*---------------------------------------------*\
            | Fans back to the BIOS before we go            |
            \*---------------------------------------------*/
            TrapShackFanHost::Stop();
            TrapShackFanBridge::Stop();
            TrapShackCoolers::Stop(service_pc_off);
        }
    }

    /*-----------------------------------------------------*\
    | Call ServiceShutdown to allow operations before       |
    | controllers are closed and deleted. Only runs when    |
    | running as a background service (headless server).    |
    \*-----------------------------------------------------*/
    ResourceManager::get()->ServiceShutdown();

    /*-----------------------------------------------------*\
    | Clean up detected devices so destructors can run.     |
    \*-----------------------------------------------------*/
    DetectionManager::get()->Cleanup();

    LOG_TRACE("TrapShack RGB finishing with exit code %d", exitval);

    return exitval;
}
