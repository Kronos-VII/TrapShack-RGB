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

#include <algorithm>
#include <string>

namespace aio
{

/*---------------------------------------------------------*\
| When ASUS was asked, as its update checker notes it in    |
| dataconfiglist.ini: "20261221164414". Empty: it doesn't   |
| say, or the file is just being written                    |
\*---------------------------------------------------------*/
inline std::string AskedIn(std::string contents)
{
    const std::string NAME   = "SyncTime=";
    const size_t      DIGITS = 14;

    contents.erase(std::remove(contents.begin(), contents.end(), '\0'), contents.end());     /* it writes UTF-16 */

    const size_t      at    = contents.find(NAME);
    const std::string asked = at == std::string::npos ? "" : contents.substr(at + NAME.size(), DIGITS);
    return(asked.size() == DIGITS && asked.find_first_not_of("0123456789") == std::string::npos ? asked : "");
}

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
    virtual std::string LastAsked()             = 0;    /* see AskedIn */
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
    | True: it has the answer it was started for            |
    \*-----------------------------------------------------*/
    bool Tend(bool pause, bool check = false)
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
                asked = armoury.LastAsked();
                armoury.StartChecker();
            }
            checking = check;
            return(checking && armoury.LastAsked() > asked);
        }
        else if(paused)
        {
            paused   = false;
            checking = false;
            armoury.Start();
        }
        return(false);
    }

private:
    ArmouryCrate&   armoury;
    bool            paused      = false;
    bool            checking    = false;
    std::string     asked;                  /* the last time before this check */
};

}
