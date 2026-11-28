/*---------------------------------------------------------*\
| QMKTrapShackRGBRev9Controller.h                           |
|                                                           |
|   Driver for TrapShack RGB QMK Keyboard Protocol Revision 9 |
|   Revision 9 was initially supported by TrapShack RGB 0.6 |
|                                                           |
|   Kasper                                      10 Oct 2020 |
|   Jath03                                      28 May 2021 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "QMKTrapShackRGBBaseController.h"

class QMKTrapShackRGBRev9Controller : public QMKTrapShackRGBBaseController
{
public:
    QMKTrapShackRGBRev9Controller(hid_device *dev_handle, const char *path);
    ~QMKTrapShackRGBRev9Controller();

    //Virtual function implementations
    void            GetLEDInfo(unsigned int led);
    void            DirectModeSetSingleLED(unsigned int led, unsigned char red, unsigned char green, unsigned char blue);
    void            DirectModeSetLEDs(std::vector<RGBColor> colors, unsigned int num_colors);

    //Protocol Specific functions
    bool            GetIsModeEnabled(unsigned int mode);

private:
};
