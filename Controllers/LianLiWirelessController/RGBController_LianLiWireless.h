/*---------------------------------------------------------*\
| RGBController_LianLiWireless.h                            |
|                                                           |
|   RGBController for Lian Li wireless fans and Strimers    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <memory>
#include "LianLiWirelessDongle.h"
#include "RGBController.h"

class RGBController_LianLiWireless : public RGBController
{
public:
    RGBController_LianLiWireless(std::shared_ptr<LianLiWireless::Dongle> dongle_ptr, const LianLiWireless::DeviceInfo& info);
    ~RGBController_LianLiWireless();

    void SetupZones();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();

private:
    void Upload();

    std::shared_ptr<LianLiWireless::Dongle> dongle;
    LianLiWireless::DeviceInfo              device;
};
