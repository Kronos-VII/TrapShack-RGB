/*---------------------------------------------------------*\
| ArmouryPrograms.h                                         |
|                                                           |
|   Armoury Crate's services and programs on this PC. Its   |
|   services are stopped and started, never set to start    |
|   any other way than they do.                             |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackArmoury.h"

#include <windows.h>

namespace aio
{

class ArmouryPrograms : public ArmouryCrate
{
public:
    /* Waiting for a service to stop ends early when this is set */
    explicit ArmouryPrograms(HANDLE new_stop_event) : stop_event(new_stop_event) {}

    bool    Running(bool spare_checker) override;
    void    Stop(bool spare_checker) override;
    void    Start() override;
    void    StartChecker() override;
    std::string LastAsked() override;

private:
    HANDLE  stop_event;
};

}
