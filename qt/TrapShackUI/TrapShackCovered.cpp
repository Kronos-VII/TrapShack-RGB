/*---------------------------------------------------------*\
| TrapShackCovered.cpp                                      |
|                                                           |
|   Whether anybody can see a window                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackCovered.h"

#include <QWidget>

#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#endif

bool TrapShackCovered::Covers(const QRect& front, const QRect& ours)
{
    return(!ours.isEmpty() && front.contains(ours));
}

#ifdef _WIN32
/* What is seen of it, without the invisible edges Windows adds for resizing */
static QRect Seen(HWND window)
{
    RECT rect = {};

    if(FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect))))
    {
        return(QRect());
    }
    return(QRect(QPoint(rect.left, rect.top), QPoint(rect.right - 1, rect.bottom - 1)));
}

/* Overlays fill the screen too, but what is under them still shows */
static bool SeeThrough(HWND window)
{
    return((GetWindowLongPtrW(window, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) != 0);
}
#endif

bool TrapShackCovered::Unseen(const QWidget* window)
{
    if(!window->isVisible() || window->isMinimized())
    {
        return(true);
    }

#ifdef _WIN32
    const HWND ours  = (HWND)window->window()->winId();
    const HWND front = GetForegroundWindow();
    DWORD      owner = 0;

    if(front == NULL || front == GetShellWindow() || (GetWindowLongPtrW(ours, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0)
    {
        return(false);
    }

    GetWindowThreadProcessId(front, &owner);
    return(owner != GetCurrentProcessId() && !SeeThrough(front) && Covers(Seen(front), Seen(ours)));
#else
    return(false);
#endif
}
