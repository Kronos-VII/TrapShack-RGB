/*---------------------------------------------------------*\
| TrapShackFrameClock.h                                     |
|                                                           |
|   One beat for everything that moves. With a timer each,  |
|   parts fall out of step and the whole window is drawn once|
|   for every one of them; on one beat they move together and|
|   it is drawn once. It stands still while nothing moves.  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QObject>
#include <QTimer>

class TrapShackFrameClock : public QObject
{
    Q_OBJECT

public:
    static TrapShackFrameClock& Get();

signals:
    void                Fast();         /* about 60 a second: what turns or runs round */
    void                Calm();         /* about 30 a second: pictures of light        */

protected:
    void                connectNotify(const QMetaMethod& signal) override;

private:
    TrapShackFrameClock();
    void                Tick();
    void                Pace();

    QTimer              timer;
    bool                odd = false;
};
