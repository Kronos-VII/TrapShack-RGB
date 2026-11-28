/*---------------------------------------------------------*\
| TrapShackNames.h                                          |
|                                                           |
|   Your own names for devices ("Front fans", "RAM"),       |
|   shown everywhere in the app. Kept in the app's own      |
|   settings, keyed to each device, so nothing is written   |
|   to the hardware or shared with other programs.          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QString>

class RGBController;

namespace TrapShackNames
{
    QString     Name(RGBController* controller);            /* yours, or the device's own */
    QString     OriginalName(RGBController* controller);
    bool        HasCustomName(RGBController* controller);
    void        SetName(RGBController* controller, const QString& name);   /* empty = original */
}
