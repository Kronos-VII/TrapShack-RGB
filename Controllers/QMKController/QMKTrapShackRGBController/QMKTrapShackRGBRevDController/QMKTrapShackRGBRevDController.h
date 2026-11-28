/*---------------------------------------------------------*\
| QMKTrapShackRGBRevDController.h                           |
|                                                           |
|   Driver for TrapShack RGB QMK Keyboard Protocol Revision D |
|                                                           |
|   Neneya                                      26 Dec 2021 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "QMKTrapShackRGBBaseController.h"

class QMKTrapShackRGBRevDController : public QMKTrapShackRGBBaseController
{
public:
    QMKTrapShackRGBRevDController(hid_device *dev_handle, const char *path);
    ~QMKTrapShackRGBRevDController();

    //Virtual function implementations
    void            GetLEDInfo(unsigned int leds_count);
    void            DirectModeSetSingleLED(unsigned int led, unsigned char red, unsigned char green, unsigned char blue);
    void            DirectModeSetLEDs(std::vector<RGBColor> colors, unsigned int num_colors);

    //Protocol Specific functions
    std::vector<unsigned int>   GetLEDValues();
    std::vector<unsigned int>   GetEnabledModes();

private:
    std::vector<unsigned int>   led_values;
};
