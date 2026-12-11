/*---------------------------------------------------------*\
| TrapShackArmoury.h                                        |
|                                                           |
|   Pauses Armoury Crate while TrapShack runs an ASUS       |
|   cooler: both would set its pump and screen. Nothing of  |
|   it is ever disabled, so a restart of the PC brings it   |
|   back whatever happens to TrapShack.                     |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

namespace aio
{

/*---------------------------------------------------------*\
| Armoury Crate on this PC (tests have a pretend one)       |
\*---------------------------------------------------------*/
class ArmouryCrate
{
public:
    virtual ~ArmouryCrate() = default;

    virtual bool    Running() = 0;
    virtual void    Stop()    = 0;      /* without changing whether it starts with Windows */
    virtual void    Start()   = 0;      /* only what starts with Windows anyway */
};

class ArmouryPause
{
public:
    explicit ArmouryPause(ArmouryCrate& new_armoury) : armoury(new_armoury) {}

    /*-----------------------------------------------------*\
    | Every few seconds. It is stopped again when something |
    | starts it meanwhile, and started once when the pause  |
    | ends. One that was never paused is left alone.        |
    \*-----------------------------------------------------*/
    void Tend(bool pause)
    {
        if(pause)
        {
            paused = true;
            if(armoury.Running())
            {
                armoury.Stop();
            }
        }
        else if(paused)
        {
            paused = false;
            armoury.Start();
        }
    }

private:
    ArmouryCrate&   armoury;
    bool            paused = false;
};

}
