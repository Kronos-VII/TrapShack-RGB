/*---------------------------------------------------------*\
| TrapShackSetupDialog.h                                    |
|                                                           |
|   First-run setup guide: the devices that were found, a   |
|   colour, a fan preset, keeping everything running in the |
|   background, and anything that would get in the way.     |
|   Shown once; Settings can open it again.                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>

class QButtonGroup;
class QVBoxLayout;
class TrapShackFanClient;
class TrapShackToggle;
class TrapShackWindow;

class TrapShackSetupDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackSetupDialog(TrapShackWindow* window);

private:
    QWidget*                BuildDevices();
    QWidget*                BuildColour();
    QWidget*                BuildFans();
    QWidget*                BuildBackground();
    QWidget*                BuildHeadsUp();

    void                    Finish();

    TrapShackWindow*        window;
    TrapShackFanClient*     fans            = nullptr;
    QButtonGroup*           fan_choice      = nullptr;
    TrapShackToggle*        service_toggle  = nullptr;
};
