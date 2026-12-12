/*---------------------------------------------------------*\
| WindowsJpeg.h                                             |
|                                                           |
|   Frames as JPEG, made by Windows itself (WIC), so the    |
|   background service needs no image library               |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <cstdint>
#include <vector>

#include "aio/frame.h"

namespace aio
{

/* Quality 1 to 100, transparency onto black. Empty when it could not be made. Works on any thread. */
std::vector<uint8_t> WindowsJpeg(const Frame& frame, int quality);

}
