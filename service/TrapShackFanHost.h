/*---------------------------------------------------------*\
| TrapShackFanHost.h                                        |
|                                                           |
|   Runs TrapShack Fan Control (fans\TrapShackFans.exe)     |
|   from the background service, restarts it if it ever    |
|   stops, and shuts it down cleanly with the service so    |
|   the fans go back to BIOS control.                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace TrapShackFanHost
{
    static const wchar_t* const PIPE_NAME = L"\\\\.\\pipe\\TrapShackFans";

    void            Start(const std::wstring& config_dir);
    void            Stop();

    /*-----------------------------------------------------*\
    | One request, one reply over the local pipe. Empty on  |
    | failure (engine not running).                         |
    \*-----------------------------------------------------*/
    std::string     Transact(const std::string& request, unsigned int timeout_ms);
}
