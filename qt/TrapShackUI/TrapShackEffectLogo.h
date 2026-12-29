/*---------------------------------------------------------*\
| TrapShackEffectLogo.h                                     |
|                                                           |
|   The icon of an effect or scene: a fine symbol in its    |
|   own colours (or yours) on a dark tile. Drawn as shapes, |
|   so it is sharp at any size; moves gently when asked to. |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>

class TrapShackEffectLogoItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect  MEMBER effect  NOTIFY Changed)
    Q_PROPERTY(QColor color   MEMBER color   NOTIFY Changed)
    Q_PROPERTY(QColor second  MEMBER second  NOTIFY Changed)     /* the other colour of a look with two */
    Q_PROPERTY(bool   animate MEMBER animate NOTIFY Changed)

public:
    struct Pair { QColor from; QColor to; };    /* the colours a symbol runs between */

    explicit TrapShackEffectLogoItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    /* t: seconds into the movement; 0 is the still picture */
    static void         Draw(QPainter* painter, const QRectF& area, int effect, const QColor& color, const QColor& second, double t);

signals:
    void                Changed();

private:
    static void         Symbol(QPainter* painter, int effect, const Pair& colours, double t);
    void                UpdateTimer();

    int                 effect  = 0;
    QColor              color   = QColor(200, 16, 46);
    QColor              second  = Qt::transparent;
    bool                animate = false;
    QMetaObject::Connection beat;           /* there while it moves */
};
