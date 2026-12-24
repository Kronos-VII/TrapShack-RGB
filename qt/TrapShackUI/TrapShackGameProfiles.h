/*---------------------------------------------------------*\
| TrapShackGameProfiles.h                                   |
|                                                           |
|   When a game's profile comes on and when it goes again,  |
|   from the programs that run. It only decides; the games  |
|   themselves are never touched.                           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <set>
#include <string>
#include <vector>

class TrapShackGameProfiles
{
public:
    /* A program by its file name, in lower case */
    struct Rule
    {
        std::string program;
        std::string profile;
    };

    struct Step
    {
        enum Kind { STAY, APPLY, RESTORE };
        Kind        kind;
        std::string profile;        /* the one to apply */
    };

    /* What to do, now that these run. A game has to be gone twice in a row:
       some start again by themselves */
    Step                Look(const std::set<std::string>& running, const std::vector<Rule>& rules);

    /* The user picked a profile: that one stays until the game starts anew */
    void                UserChose();

    /* The last APPLY couldn't be done: it comes again */
    void                NotYet()                    { program.clear(); }

    /* As it was when TrapShack closed */
    void                Resume(const std::string& program, const std::string& profile);

    /* The last RESTORE couldn't be done: it comes again */
    void                StillOn(const std::string& program, const std::string& profile);

    const std::string&  Program() const             { return(program); }        /* the game whose profile is on */
    const std::string&  Profile() const             { return(profile); }

private:
    std::string             program;
    std::string             profile;
    int                     missed  = 0;
    std::set<std::string>   passed;     /* running, but the user picked something else */
};
