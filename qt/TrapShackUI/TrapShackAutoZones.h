/*---------------------------------------------------------*\
| TrapShackAutoZones.h                                      |
|                                                           |
|   Sizes addressable headers by themselves, so nobody is   |
|   ever asked how many LEDs their fans have                |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

class RGBController;

namespace TrapShackAutoZones
{
    /*-----------------------------------------------------*\
    | Largest size given to a header automatically. Colour  |
    | data past the last real LED simply falls off the end  |
    | of an ARGB chain, so a generous size is harmless and  |
    | covers daisy-chained fans; capped so live effects     |
    | stay cheap on the USB bus.                            |
    \*-----------------------------------------------------*/
    constexpr unsigned int AUTO_SIZE_CAP = 120;

    /*-----------------------------------------------------*\
    | Gives every resizable zone that is still empty a      |
    | working size. Returns true if anything changed, so    |
    | the caller can save the configuration once.           |
    \*-----------------------------------------------------*/
    bool Apply(RGBController* controller);

    /*-----------------------------------------------------*\
    | The size Apply() would choose for a zone              |
    \*-----------------------------------------------------*/
    unsigned int ChooseSize(unsigned int leds_min, unsigned int leds_max);
}
