/*---------------------------------------------------------*\
| TrapShackBackdrop.h                                       |
|                                                           |
|   What the whole interface sits on: black with thin smoke |
|   drifting over it, as seen through dark glass, and       |
|   ribbons of the accent colour flowing through the foot   |
|   of the side bar and the corners. Painted once at half   |
|   size and kept; a new colour or window size paints it    |
|   again, at most a few times a second                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QTimer>
#include <vector>

class TrapShackBackdropItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor ground  MEMBER ground  NOTIFY Changed)
    Q_PROPERTY(QColor side    MEMBER side    NOTIFY Changed)
    Q_PROPERTY(QColor accent  MEMBER accent  NOTIFY Changed)
    Q_PROPERTY(QColor accent2 MEMBER accent2 NOTIFY Changed)
    Q_PROPERTY(qreal  sideWidth MEMBER sideWidth NOTIFY Changed)

public:
    explicit TrapShackBackdropItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

protected:
    void                geometryChange(const QRectF& now, const QRectF& before) override;

private:
    QColor              ground    = QColor(0x0D, 0x0E, 0x11);
    QColor              side      = QColor(0x10, 0x11, 0x15);
    QColor              accent    = QColor(0xEF, 0x17, 0x30);
    QColor              accent2   = QColor(0xEF, 0x17, 0x30);
    qreal               sideWidth = 0.0;
    QTimer              later;
    QSize               smoke_size;             /* what smoke was made for */
    std::vector<float>  smoke;                  /* how thick it is, 0 to 1, for every point of the picture */
};
