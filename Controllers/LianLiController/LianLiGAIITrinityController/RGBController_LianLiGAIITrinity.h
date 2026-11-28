/*---------------------------------------------------------*\
| RGBController_LianLiGAIITrinity.h                         |
|                                                           |
|   RGBController for Lian Li GAII Trinity                  |
|                                                           |
|   Michael Losert                              27 Oct 2023 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "LianLiGAIITrinityController.h"
#include "RGBController.h"

class RGBController_LianLiGAIITrinity : public RGBController
{
public:
    RGBController_LianLiGAIITrinity(LianLiGAIITrinityController* controller_ptr);
    ~RGBController_LianLiGAIITrinity();

    void SetupZones();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();

    LianLiGAIITrinityController::GAII_Direction TrapShackRGBDirection2GAIIDirection(unsigned int trapshackrgb_direction)
    {
        if(trapshackrgb_direction == MODE_DIRECTION_LEFT)
            return LianLiGAIITrinityController::GAII_Direction::D_LEFT;

        return LianLiGAIITrinityController::GAII_Direction::D_RIGHT;
    }

private:
    LianLiGAIITrinityController* controller;
};
