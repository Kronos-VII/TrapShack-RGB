/*---------------------------------------------------------*\
| TrapShackPlotLine.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPlotLine.h"

#include <QLinearGradient>
#include <QPainter>
#include <algorithm>

TrapShackPlotLineItem::TrapShackPlotLineItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackPlotLineItem::Changed, this, [this]() { Repaint(); });
}

void TrapShackPlotLineItem::paint(QPainter* painter)
{
    /* Room for half the line at the very top and bottom */
    const qreal edge = lineWidth / 2.0 + halo;
    const qreal high = height() - edge * 2.0;
    const qreal side = halo > 0.0 ? edge : 0.0;
    QPolygonF   line;

    painter->setRenderHint(QPainter::Antialiasing, true);

    for(qsizetype i = 0; i + 1 < points.size(); i += 2)
    {
        if(points[i + 1] < 0.0)
        {
            Stretch(painter, line);
            line.clear();
            continue;
        }
        line << QPointF(side + points[i] * (width() - side * 2.0), edge + (1.0 - std::min<qreal>(points[i + 1], 1.0)) * high);
    }
    Stretch(painter, line);
}

void TrapShackPlotLineItem::Stretch(QPainter* painter, const QPolygonF& line) const
{
    if(line.size() < 2)
    {
        return;
    }

    if(fill > 0.0)
    {
        QPolygonF area = line;
        area << QPointF(line.last().x(), height()) << QPointF(line.first().x(), height());

        QColor top = color, foot = color;
        top.setAlphaF((float)fill);
        foot.setAlphaF((float)(fill * 0.12));

        QLinearGradient shade(0.0, line.boundingRect().top(), 0.0, height());
        shade.setColorAt(0.0, top);
        shade.setColorAt(1.0, foot);
        painter->setPen(Qt::NoPen);
        painter->setBrush(shade);
        painter->drawPolygon(area);
    }

    painter->setBrush(Qt::NoBrush);
    for(int i = 4; halo > 0.0 && i > 0; i--)
    {
        QColor light = color;
        light.setAlphaF(0.10f);
        painter->setPen(QPen(light, lineWidth + halo * 2.0 * i / 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawPolyline(line);
    }

    QPen pen(color, lineWidth, dashed ? Qt::CustomDashLine : Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if(dashed)
    {
        pen.setDashPattern({ 4.0, 3.0 });
    }
    painter->setPen(pen);
    painter->drawPolyline(line);
}
