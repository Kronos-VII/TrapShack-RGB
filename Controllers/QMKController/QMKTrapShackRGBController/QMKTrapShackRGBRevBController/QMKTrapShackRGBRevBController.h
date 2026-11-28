/*---------------------------------------------------------*\
| QMKTrapShackRGBRevBController.h                           |
|                                                           |
|   Driver for TrapShack RGB QMK Keyboard Protocol Revision B |
|                                                           |
|   Kasper                                      28 Jun 2021 |
|   Jath03                                      28 May 2021 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "QMKTrapShackRGBBaseController.h"

class QMKTrapShackRGBRevBController : public QMKTrapShackRGBBaseController
{
public:
    QMKTrapShackRGBRevBController(hid_device *dev_handle, const char *path);
    ~QMKTrapShackRGBRevBController();

    //Virtual function implementations
    void            GetLEDInfo(unsigned int leds_count);
    void            DirectModeSetSingleLED(unsigned int led, unsigned char red, unsigned char green, unsigned char blue);
    void            DirectModeSetLEDs(std::vector<RGBColor> colors, unsigned int num_colors);

    //Protocol Specific functions
    std::vector<unsigned int>   GetEnabledModes();

private:
};
