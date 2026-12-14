/*---------------------------------------------------------*\
| TrapShackCoolers.h                                        |
|                                                           |
|   AIO coolers and screens in the background service       |
|   (Windows): finds them, runs the cooler hub, serves the  |
|   app over \\.\pipe\TrapShackCoolers and starts the       |
|   screen player only while a live face or GIF is chosen.  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace TrapShackCoolers
{
    static const wchar_t* const PIPE_NAME = L"\\\\.\\pipe\\TrapShackCoolers";

    void            Start(const std::wstring& config_dir);
    void            Stop(bool pc_off);      /* pc_off: Windows shuts down, not only the service */

    /*-----------------------------------------------------*\
    | The PC goes to sleep, also what Windows calls a shut  |
    | down with fast startup on: screens go off. Suspend()  |
    | returns once they are, or after two seconds.          |
    \*-----------------------------------------------------*/
    void            Suspend();
    void            Resume();

    /*-----------------------------------------------------*\
    | The app: one request, one reply. Empty when the       |
    | service is not running.                               |
    \*-----------------------------------------------------*/
    std::string     Transact(const std::string& request, unsigned int timeout_ms);
}
