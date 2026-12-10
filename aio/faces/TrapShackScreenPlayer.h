/*---------------------------------------------------------*\
| TrapShackScreenPlayer.h                                   |
|                                                           |
|   TrapShackRGB.exe --screen-player: a small process the   |
|   service starts only while a screen shows a live face or |
|   a GIF. It reads what to draw (one JSON line a second)   |
|   on its input and writes finished frames to its output;  |
|   it ends when its input closes.                          |
|                                                           |
|   Faces are redrawn once a second and sent only when      |
|   something on them changed; GIFs play at their own pace. |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

namespace TrapShackScreenPlayer
{
    int Run(int argc, char* argv[]);
}
