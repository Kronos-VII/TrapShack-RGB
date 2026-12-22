/*---------------------------------------------------------*\
| TrapShackColorWheel.h                                     |
|                                                           |
|   A ring of every hue, with the square of one hue in it:  |
|   saturation across, brightness up                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

class TrapShackColorWheelItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(qreal hue MEMBER hue NOTIFY Changed)

public:
    /* As parts of the wheel's width */
    static constexpr qreal BAND   = 0.135;
    static constexpr qreal SQUARE = 0.452;

    explicit TrapShackColorWheelItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    qreal               hue = 0.0;
};
