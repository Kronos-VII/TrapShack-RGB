/*---------------------------------------------------------*\
| TrapShackReliability.h                                    |
|                                                           |
|   Keeps detection and startup dependable:                 |
|                                                           |
|   TrapShackSafety                                         |
|     One misbehaving device driver must never take all     |
|     lighting down. Each detector leaves a breadcrumb      |
|     while it runs. If the process dies inside one twice,  |
|     or one freezes for 90 seconds, it is skipped from     |
|     then on and the app says which and offers to retry.   |
|     A frozen detector in the background service ends the  |
|     service so Windows restarts it without that detector. |
|                                                           |
|   TrapShackBootRetry                                      |
|     Remembers which devices you normally have. If some    |
|     are missing right after startup (USB, the SMBus       |
|     driver or the network not ready yet), it looks again  |
|     after 20 and 60 seconds and lights them up.           |
|                                                           |
|   No Qt here: this runs in the headless service too.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>
#include "filesystem.h"

namespace TrapShackSafety
{
    static const char* const SETTINGS_KEY   = "TrapShackSafety";
    static const char* const I2C_BUS_STAGE  = "SMBus interfaces";

    /*-----------------------------------------------------*\
    | Call once, before the first detection, in the process |
    | that owns the devices                                 |
    \*-----------------------------------------------------*/
    void    Init(const filesystem::path& config_dir, bool exit_on_freeze);

    bool    IsQuarantined(const std::string& detector);
    void    BeginDetector(const std::string& detector);
    void    EndDetector();
    void    DetectionFinished();

    struct Entry
    {
        std::string name;
        std::string reason;     /* "crashed" or "froze" */
    };
}

namespace TrapShackBootRetry
{
    static const char* const SETTINGS_KEY   = "TrapShackDevices";

    void    Start();

    /*-----------------------------------------------------*\
    | Devices that come back by themselves are not waited   |
    | for: USB HID devices (hotplug) and Lian Li wireless   |
    | devices (their own watcher)                           |
    \*-----------------------------------------------------*/
    bool    SelfHealing(const std::string& location);
}
