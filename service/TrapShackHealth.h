/*---------------------------------------------------------*\
| TrapShackHealth.h                                         |
|                                                           |
|   Explains why motherboard and RAM lighting might be      |
|   missing or flickering, in plain words, with a one-click |
|   fix where there is one:                                 |
|     - the PawnIO driver is not installed                  |
|     - a vendor lighting service (ASUS Aura, Armoury       |
|       Crate, MSI Center, Gigabyte RGB Fusion, ASRock      |
|       Polychrome, Corsair iCUE, SignalRGB) is using the   |
|       same SMBus connection                               |
|     - HWiNFO is polling the same bus                      |
|                                                           |
|   Checked after every scan in the process that owns the   |
|   devices and published under the "TrapShackHealth"       |
|   settings key for the app to show.                       |
|                                                           |
|   Windows only.                                           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

namespace TrapShackHealth
{
    static const char* const SETTINGS_KEY = "TrapShackHealth";

    void    Start();

    /*-----------------------------------------------------*\
    | Elevated helpers (run through --disable-conflicts and |
    | --install-pawnio). Every service change is recorded   |
    | so uninstalling TrapShack RGB puts it back.           |
    \*-----------------------------------------------------*/
    int     DisableConflicts(const std::string& service_names_csv);
    int     InstallPawnIO();

    bool    PawnIOInstalled();
    bool    PawnIOBundled();
}
