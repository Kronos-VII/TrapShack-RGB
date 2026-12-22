/*---------------------------------------------------------*\
| TrapShackColorWheel.cpp                                   |
|                                                           |
|   Red is at the right, and the hues run against the clock |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackColorWheel.h"

#include <QConicalGradient>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

TrapShackColorWheelItem::TrapShackColorWheelItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackColorWheelItem::Changed, this, [this]() { Repaint(); });
}

void TrapShackColorWheelItem::paint(QPainter* painter)
{
    const qreal   side = std::min(width(), height());
    const QPointF middle(width() / 2.0, height() / 2.0);

    QConicalGradient hues(middle, 0.0);
    for(int i = 0; i <= 12; i++) hues.setColorAt(i / 12.0, QColor::fromHsvF(i % 12 / 12.0f, 1.0f, 1.0f));

    QPainterPath ring;
    ring.addEllipse(middle, side / 2.0 - 0.5, side / 2.0 - 0.5);
    ring.addEllipse(middle, side * (0.5 - BAND), side * (0.5 - BAND));
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillPath(ring, hues);

    const qreal     half = side * SQUARE / 2.0;
    const QRectF    square(middle.x() - half, middle.y() - half, half * 2.0, half * 2.0);
    QLinearGradient across(square.topLeft(), square.topRight());
    QLinearGradient down(square.topLeft(), square.bottomLeft());
    across.setColorAt(0.0, Qt::white);
    across.setColorAt(1.0, QColor::fromHsvF((float)std::clamp(hue, 0.0, 1.0), 1.0f, 1.0f));
    down.setColorAt(0.0, QColor(0, 0, 0, 0));
    down.setColorAt(1.0, Qt::black);
    painter->fillRect(square, across);
    painter->fillRect(square, down);
}
