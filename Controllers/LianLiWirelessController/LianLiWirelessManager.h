/*---------------------------------------------------------*\
| LianLiWirelessManager.h                                   |
|                                                           |
|   Connects the Lian Li wireless dongle to the device list |
|   and to the app:                                         |
|     - adds devices that switch on (or get paired) later   |
|     - picks the dongles up if they are plugged in later   |
|       or L-Connect 3 is closed                            |
|     - runs pair / unpair requests from the app            |
|                                                           |
|   It runs wherever devices are detected: inside the       |
|   background service, or in the app when there is none.   |
|   The app talks to it through two settings keys, which    |
|   already travel between the app and the service:         |
|     LianLiWireless         state, written here            |
|     LianLiWirelessCommand  requests, written by the app   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <vector>

class RGBController;

namespace LianLiWireless
{
    namespace Manager
    {
        static const char* const STATE_KEY      = "LianLiWireless";
        static const char* const COMMAND_KEY    = "LianLiWirelessCommand";

        /*-------------------------------------------------*\
        | Called by the detector on every scan              |
        \*-------------------------------------------------*/
        std::vector<RGBController*> Detect();
    }
}
