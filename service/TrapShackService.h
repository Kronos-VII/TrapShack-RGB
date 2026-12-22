/*---------------------------------------------------------*\
| TrapShackService.h                                        |
|                                                           |
|   Install, remove, start and query the TrapShack RGB      |
|   background lighting service (Windows only)              |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace TrapShackService
{
    /*-----------------------------------------------------*\
    | Service identity                                      |
    \*-----------------------------------------------------*/
    extern const char*      SERVICE_NAME;           /* "TrapShackRGB"   */
    extern const wchar_t*   SERVICE_NAME_W;
    extern const wchar_t*   SERVICE_DISPLAY_NAME_W; /* "TrapShack RGB"  */

    enum State
    {
        STATE_NOT_INSTALLED,
        STATE_STOPPED,
        STATE_STARTING,
        STATE_RUNNING,
        STATE_STOPPING,
        STATE_UNKNOWN
    };

    /*-----------------------------------------------------*\
    | Queries (no admin rights needed)                      |
    \*-----------------------------------------------------*/
    State                   QueryState();
    bool                    IsInstalled();

    /*-----------------------------------------------------*\
    | Whether the installed service runs this same build.   |
    | An older service doesn't know newer effects, so the   |
    | app offers to update it.                              |
    \*-----------------------------------------------------*/
    std::wstring            InstalledBinaryPath();
    bool                    IsCurrentBuild();

    /*-----------------------------------------------------*\
    | Start the service and wait for it to report running.  |
    | Works without admin rights because Install() grants  |
    | interactive users start permission.                   |
    \*-----------------------------------------------------*/
    bool                    StartAndWait(unsigned int timeout_ms);

    /*-----------------------------------------------------*\
    | Admin-only operations, used by the installer and by   |
    | the elevated helper the app launches.  Return 0 on    |
    | success or a Win32 error code.                        |
    \*-----------------------------------------------------*/
    int                     Install(bool start_now);
    int                     Uninstall();
    int                     Stop();             /* until it is started again or the PC restarts */

    /*-----------------------------------------------------*\
    | Copy the user's lighting data between the per-user    |
    | folder and the service folder                         |
    \*-----------------------------------------------------*/
    void                    CopyUserDataToService();
    void                    CopyServiceDataToUser();

    /*-----------------------------------------------------*\
    | Re-run this exe elevated (UAC prompt) with the given  |
    | arguments.  Blocks until it exits.  Returns the exit  |
    | code, or -1 if the user cancelled the UAC prompt.     |
    \*-----------------------------------------------------*/
    int                     RunElevated(const std::wstring& arguments);

    /*-----------------------------------------------------*\
    | (admin) Stop the service and point it at this build.  |
    | The app then restarts it through the hand-off.        |
    \*-----------------------------------------------------*/
    int                     Update();

    /*-----------------------------------------------------*\
    | (service, at start) make sure Windows restarts it if  |
    | it ever crashes or stops with an error                |
    \*-----------------------------------------------------*/
    void                    EnsureRecovery();

    /*-----------------------------------------------------*\
    | Wait for a process to exit (used for the hand-over    |
    | between the old and the restarted app window)         |
    \*-----------------------------------------------------*/
    void                    WaitForProcessExit(unsigned long pid, unsigned int timeout_ms);

    /*-----------------------------------------------------*\
    | Paths                                                 |
    \*-----------------------------------------------------*/
    std::wstring            GetExePath();
    std::wstring            GetServiceConfigDir();
    std::wstring            GetUserConfigDir();
}
