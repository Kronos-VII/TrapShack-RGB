/*---------------------------------------------------------*\
| TrapShackFanBridge.h                                      |
|                                                           |
|   Lets TrapShack Fan Control drive fans on devices the    |
|   lighting side already owns (Lian Li wireless today), so |
|   two programs never fight over the same USB device.      |
|                                                           |
|   Local pipe \\.\pipe\TrapShackFanBridge, SYSTEM and      |
|   administrators only (the fan engine runs as SYSTEM).    |
|                                                           |
|     {"cmd":"list"}                      -> {"fans":[...]} |
|     {"cmd":"set","id":..,"percent":..}  -> {"ok":true}    |
|     {"cmd":"release","id":..}           -> {"ok":true}    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace TrapShackFanBridge
{
    void            Start();
    void            Stop();

    /*-----------------------------------------------------*\
    | Request handling, separate from the pipe for tests    |
    \*-----------------------------------------------------*/
    std::string     Handle(const std::string& request);

    /*-----------------------------------------------------*\
    | Hand back fans the engine stopped asking for (10 s)   |
    \*-----------------------------------------------------*/
    void            Housekeeping();
}
