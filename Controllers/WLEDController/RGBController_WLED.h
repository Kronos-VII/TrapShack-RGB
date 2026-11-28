/*---------------------------------------------------------*\
| RGBController_WLED.h                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "DDPController.h"
#include "RGBController.h"
#include "WLEDController.h"

class RGBController_WLED : public RGBController
{
public:
    explicit RGBController_WLED(const WLEDInfo& wled_info);
    ~RGBController_WLED();

    void SetupZones();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();

private:
    WLEDInfo        info;
    DDPController*  ddp             = nullptr;
    bool            streaming       = false;
    std::vector<int> effect_ids;    /* WLED effect index per mode, -1 for Direct / Off */
};
