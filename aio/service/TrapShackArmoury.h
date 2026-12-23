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

    /*-----------------------------------------------------*\
    | spare_checker: all of it but the service that asks    |
    | ASUS for new versions, which leaves a cooler alone    |
    \*-----------------------------------------------------*/
    virtual bool    Running(bool spare_checker) = 0;
    virtual void    Stop(bool spare_checker)    = 0;    /* without changing whether it starts with Windows */
    virtual void    Start()                     = 0;    /* only what starts with Windows anyway */
    virtual void    StartChecker()              = 0;
};

class ArmouryPause
{
public:
    explicit ArmouryPause(ArmouryCrate& new_armoury) : armoury(new_armoury) {}

    /*-----------------------------------------------------*\
    | Every few seconds. It is stopped again when something |
    | starts it meanwhile, and started once when the pause  |
    | ends. One that was never paused is left alone. During |
    | a check its update checker runs, and nothing else.    |
    \*-----------------------------------------------------*/
    void Tend(bool pause, bool check = false)
    {
        if(pause)
        {
            paused = true;
            if(armoury.Running(check))
            {
                armoury.Stop(check);
            }
            if(check && !checking)
            {
                armoury.StartChecker();
            }
            checking = check;
        }
        else if(paused)
        {
            paused   = false;
            checking = false;
            armoury.Start();
        }
    }

private:
    ArmouryCrate&   armoury;
    bool            paused      = false;
    bool            checking    = false;
};

}
