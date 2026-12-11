/*---------------------------------------------------------*\
| TrapShackPipe.h                                           |
|                                                           |
|   Local pipes between TrapShack's own programs: one       |
|   request, one reply. Nothing here waits forever, so a    |
|   program that connects and goes silent holds nobody up.  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <functional>
#include <string>

namespace TrapShackPipe
{
    struct Server
    {
        const wchar_t*  name;               /* \\.\pipe\... */
        const wchar_t*  access;             /* who may connect, as SDDL */
        size_t          longest_request;
        std::function<std::string(const std::string&)> handle;
    };

    /*-----------------------------------------------------*\
    | Answers requests one at a time until stop is set      |
    \*-----------------------------------------------------*/
    void            Serve(const Server& server, HANDLE stop);

    /*-----------------------------------------------------*\
    | The other end. Empty when nobody answers in time.     |
    \*-----------------------------------------------------*/
    std::string     Transact(const wchar_t* name, const std::string& request, unsigned int timeout_ms);
}
