/*---------------------------------------------------------*\
| TrapShackSurface.h                                        |
|                                                           |
|   What the interface is made of: the panels, buttons and  |
|   tabs, with their sheen and edges. Drawn once           |
|   and kept until its size or colour changes               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>
#include <QString>

/* The accent as a ground for white words: deep enough to read them on, whatever the accent */
QColor AccentGround(const QColor& accent);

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
        PanelLit,       /* a panel with a faint light along its foot    */
        Card,           /* a panel in a panel, with the same light      */
        Tile,           /* a panel in a panel                           */
        TileOn,         /* the chosen one                               */
        RowOn,          /* the chosen one of a list: darker inside      */
        Dashed,         /* only a dashed line round something */
        Button,
        Field,
        Bright,         /* the open tab or page, the preset in use, the one thing to press */
        Badge,          /* round the icon of a reading                  */
        Frame           /* the edge of the window                       */
    };
    Q_ENUM(Look)

    /* Space round the shape for its shadow. The item is this much larger on every side */
    static constexpr qreal ROOM = 7.0;

    explicit TrapShackSurfaceItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    QColor              Accent() const  { return(accent); }
    void                SetAccent(const QColor& color);

    Look                look    = Panel;
    QColor              accent  = QColor(0xE5, 0x09, 0x14);
    qreal               radius  = 12.0;
    bool                hovered = false;
    bool                pressed = false;
    QColor              edge    = QColor(0, 0, 0, 0);
};
