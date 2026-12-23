/*---------------------------------------------------------*\
| TrapShackWordmark.h                                       |
|                                                           |
|   The name of the app as it is written on the banner and  |
|   on the screen of a cooler: TrapShack in brushed silver, |
|   RGB in the accent. Outlines, so it is sharp at any size |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>

class TrapShackWordmarkItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(Setting setting MEMBER setting NOTIFY Changed)
    Q_PROPERTY(QColor  accent  MEMBER accent  NOTIFY Changed)

public:
    enum Setting
    {
        OneLine,
        Stacked,        /* RGB under TrapShack                        */
        Upright         /* the same, standing straight: the side bar  */
    };
    Q_ENUM(Setting)

    explicit TrapShackWordmarkItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    /* As large as fits in the middle of area. It keeps its shape */
    static qreal        Shape(Setting setting);         /* its width in heights */
    static void         Draw(QPainter* painter, const QRectF& area, Setting setting, const QColor& accent);

signals:
    void                Changed();

private:
    Setting             setting = OneLine;
    QColor              accent  = QColor(0xE5, 0x09, 0x14);
};
