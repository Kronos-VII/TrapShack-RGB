/*---------------------------------------------------------*\
| TrapShackPlotLine.h                                       |
|                                                           |
|   One line of a chart: sparklines, histories and fan      |
|   curves. Points come as x, y, x, y ... from 0 to 1, with |
|   0 at the bottom; a y below 0 leaves a gap. Drawn with   |
|   QPainter, so it looks the same with and without the     |
|   graphics card, and only when something changes          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>
#include <QList>

class TrapShackPlotLineItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QList<qreal> points    MEMBER points    NOTIFY Changed)
    Q_PROPERTY(QColor       color     MEMBER color     NOTIFY Changed)
    Q_PROPERTY(qreal        lineWidth MEMBER lineWidth NOTIFY Changed)
    Q_PROPERTY(qreal        fill      MEMBER fill      NOTIFY Changed)     /* how strong the colour is under the line, at its top; 0: none */
    Q_PROPERTY(qreal        halo      MEMBER halo      NOTIFY Changed)     /* how far the line shines round itself; it keeps that much room */
    Q_PROPERTY(bool         dashed    MEMBER dashed    NOTIFY Changed)

public:
    explicit TrapShackPlotLineItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                Stretch(QPainter* painter, const QPolygonF& line) const;

    QList<qreal>        points;
    QColor              color     = QColor(0xE6, 0x00, 0x12);
    qreal               lineWidth = 2.0;
    qreal               fill      = 0.0;
    qreal               halo      = 0.0;
    bool                dashed    = false;
};
