/*---------------------------------------------------------*\
| TrapShackAutoZones.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackAutoZones.h"
#include "LogManager.h"
#include "RGBController.h"

namespace TrapShackAutoZones
{

unsigned int ChooseSize(unsigned int leds_min, unsigned int leds_max)
{
    unsigned int size = (leds_max < AUTO_SIZE_CAP) ? leds_max : AUTO_SIZE_CAP;

    if(size < leds_min)
    {
        size = leds_min;
    }

    return(size);
}

bool Apply(RGBController* controller)
{
    bool changed = false;

    for(unsigned int zone_idx = 0; zone_idx < controller->GetZoneCount(); zone_idx++)
    {
        unsigned int flags = controller->GetZoneFlags(zone_idx);

        if(!(flags & (ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE | ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE_EFFECTS_ONLY)))
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Only empty zones: a size the user or an earlier   |
        | run chose is kept                                 |
        \*-------------------------------------------------*/
        if(controller->GetZoneLEDsCount(zone_idx) > 0)
        {
            continue;
        }

        unsigned int size = ChooseSize(controller->GetZoneLEDsMin(zone_idx), controller->GetZoneLEDsMax(zone_idx));

        if(size == 0)
        {
            continue;
        }

        controller->ResizeZone((int)zone_idx, (int)size);
        changed = true;

        LOG_INFO("[TrapShack] Sized %s / %s to %u LEDs automatically",
                 controller->GetName().c_str(), controller->GetZoneName(zone_idx).c_str(), size);
    }

    return(changed);
}

}
