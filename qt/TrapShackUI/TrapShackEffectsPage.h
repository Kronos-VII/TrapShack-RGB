/*---------------------------------------------------------*\
| TrapShackEffectsPage.h                                    |
|                                                           |
|   The Effects tab: the effect grid and speed, with its    |
|   own live preview. The controls themselves belong to     |
|   the Lighting page (one source of truth); this page      |
|   just gives them their own place.                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>

class TrapShackWindow;

class TrapShackEffectsPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackEffectsPage(TrapShackWindow* window);
};
