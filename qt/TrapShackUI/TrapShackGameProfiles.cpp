/*---------------------------------------------------------*\
| TrapShackGameProfiles.cpp                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackGameProfiles.h"

#include <algorithm>

static const int GONE_AFTER = 2;

TrapShackGameProfiles::Step TrapShackGameProfiles::Look(const std::set<std::string>& running, const std::vector<Rule>& rules)
{
    for(auto it = passed.begin(); it != passed.end();)
    {
        it = running.count(*it) ? std::next(it) : passed.erase(it);
    }

    if(!program.empty())
    {
        const auto mine = std::find_if(rules.begin(), rules.end(), [this](const Rule& rule) { return(rule.program == program); });

        if(mine != rules.end() && running.count(program))
        {
            missed = 0;
            if(mine->profile == profile) return(Step { Step::STAY, "" });
            profile = mine->profile;
            return(Step { Step::APPLY, profile });
        }
        if(mine != rules.end() && ++missed < GONE_AFTER)
        {
            return(Step { Step::STAY, "" });
        }
    }

    const bool was_on = !program.empty();
    const auto next   = std::find_if(rules.begin(), rules.end(), [&](const Rule& rule) { return(running.count(rule.program) && !passed.count(rule.program)); });

    missed = 0;
    if(next != rules.end())
    {
        program = next->program;
        profile = next->profile;
        return(Step { Step::APPLY, profile });
    }

    program.clear();
    profile.clear();
    return(Step { was_on ? Step::RESTORE : Step::STAY, "" });
}

void TrapShackGameProfiles::UserChose()
{
    if(!program.empty()) passed.insert(program);
    program.clear();
    profile.clear();
}

void TrapShackGameProfiles::Resume(const std::string& was_program, const std::string& was_profile)
{
    program = was_program;
    profile = was_profile;
    missed  = 0;
}

void TrapShackGameProfiles::StillOn(const std::string& was_program, const std::string& was_profile)
{
    Resume(was_program, was_profile);
    missed = GONE_AFTER - 1;
}
