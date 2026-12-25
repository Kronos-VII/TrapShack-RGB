/*---------------------------------------------------------*\
| TrapShackCovered.h                                        |
|                                                           |
|   Whether anybody can see a window: a game or another     |
|   window may lie over all of it                           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QRect>

class QWidget;

namespace TrapShackCovered
{
    /* The window in front hides all of ours */
    bool    Covers(const QRect& front, const QRect& ours);

    /* Hidden, minimized, or under the window the user works in */
    bool    Unseen(const QWidget* window);
}
