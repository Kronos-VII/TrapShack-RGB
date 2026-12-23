/*---------------------------------------------------------*\
| TrapShackSurface.h                                        |
|                                                           |
|   What the interface is made of: the panels, buttons and  |
|   tabs, with their sheen, edge light and glow. Drawn once |
|   and kept until its size or colour changes               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>
#include <QString>

class TrapShackSurfaceItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(Look   look    MEMBER look    NOTIFY Changed)
    Q_PROPERTY(QColor accent  READ Accent WRITE SetAccent NOTIFY Changed)
    Q_PROPERTY(qreal  radius  MEMBER radius  NOTIFY Changed)
    Q_PROPERTY(bool   hovered MEMBER hovered NOTIFY Changed)
    Q_PROPERTY(bool   pressed MEMBER pressed NOTIFY Changed)
    /* A line of its own round it, over the usual one */
    Q_PROPERTY(QColor edge    MEMBER edge    NOTIFY Changed)

public:
    enum Look
    {
        Panel,          /* black metal, its upper edge catching the light */
        PanelLit,       /* a panel, lit by the accent from below        */
        Stat,           /* a panel, lit by the accent from its left     */
        Card,           /* a panel in a panel, on a pool of light       */
        Tile,           /* a panel in a panel                           */
        TileOn,         /* the chosen one                               */
        RowOn,          /* the chosen one of a list: darker inside      */
        Button,
        Field,
        Bright,         /* the open tab or page, the preset in use, the one thing to press */
        Badge,          /* round the icon of a reading                  */
        Frame           /* the edge of the window                       */
    };
    Q_ENUM(Look)

    /* Space round the shape for its glow and shadow. The item is this much larger on every side */
    static constexpr qreal ROOM = 12.0;

    explicit TrapShackSurfaceItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    QColor              Accent() const  { return(accent); }
    void                SetAccent(const QColor& color);

    Look                look    = Panel;
    QColor              accent  = QColor(0xE6, 0x00, 0x12);
    qreal               radius  = 12.0;
    bool                hovered = false;
    bool                pressed = false;
    QColor              edge    = QColor(0, 0, 0, 0);
};
