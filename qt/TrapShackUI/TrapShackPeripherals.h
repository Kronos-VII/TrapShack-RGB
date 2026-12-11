/*---------------------------------------------------------*\
| TrapShackPeripherals.h                                    |
|                                                           |
|   Keyboards, mice and the like (mousepads, headsets,      |
|   keypads, game controllers, laptop keyboards) are left   |
|   completely alone until they are switched on in Devices: |
|   their detectors do not run, so nothing is opened and    |
|   nothing is sent.                                        |
|                                                           |
|   No Qt here: the headless service asks IsOff() too.      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>

namespace TrapShackPeripherals
{
    struct Entry
    {
        std::string name;           /* the detector's */
        std::string kind;           /* keyboard, mouse, mousemat, headset, keypad, gamepad or laptop */
        bool        on      = false;
        bool        found   = false; /* plugged in, going by the last scan */
    };

    /*-----------------------------------------------------*\
    | For detection                                         |
    \*-----------------------------------------------------*/
    bool                IsOff(const std::string& detector);
    void                Found(const std::string& detector);     /* its device is here, but it is off */

    /*-----------------------------------------------------*\
    | For the Devices page. A change takes a rescan.        |
    \*-----------------------------------------------------*/
    std::vector<Entry>  List();
    void                Set(const std::string& detector, bool on);
}
