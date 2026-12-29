/*---------------------------------------------------------*\
| TrapShackFrameClock.cpp                                   |
|                                                           |
|   See TrapShackFrameClock.h                               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFrameClock.h"

#include <QMetaMethod>

namespace
{
    const int FAST_MS = 16;
    const int CALM_MS = 33;
}

TrapShackFrameClock& TrapShackFrameClock::Get()
{
    static TrapShackFrameClock clock;
    return(clock);
}

TrapShackFrameClock::TrapShackFrameClock()
{
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &TrapShackFrameClock::Tick);
}

void TrapShackFrameClock::connectNotify(const QMetaMethod& signal)
{
    Q_UNUSED(signal)
    Pace();
}

/*---------------------------------------------------------*| Only as fast as what is moving needs                      |
\*---------------------------------------------------------*/
void TrapShackFrameClock::Pace()
{
    const bool fast = isSignalConnected(QMetaMethod::fromSignal(&TrapShackFrameClock::Fast));
    const bool calm = isSignalConnected(QMetaMethod::fromSignal(&TrapShackFrameClock::Calm));
    const int  ms   = fast ? FAST_MS : CALM_MS;

    if(!fast && !calm)                                   timer.stop();
    else if(!timer.isActive() || timer.interval() != ms) timer.start(ms);
}

void TrapShackFrameClock::Tick()
{
    odd = !odd;
    if(timer.interval() == CALM_MS || odd) emit Calm();
    emit Fast();
    Pace();
}
