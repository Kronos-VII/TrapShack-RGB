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
    void            Stop();

    /*-----------------------------------------------------*\
    | The app: one request, one reply. Empty when the       |
    | service is not running.                               |
    \*-----------------------------------------------------*/
    std::string     Transact(const std::string& request, unsigned int timeout_ms);
}
