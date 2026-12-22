/*---------------------------------------------------------*\
| TrapShackLogo.h                                           |
|                                                           |
|   The TrapShack RGB logo, drawn: a white seven blade fan  |
|   on black, in a ring of light or on its rounded square   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>

class TrapShackLogoItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(Look   look   MEMBER look   NOTIFY Changed)
    Q_PROPERTY(QColor accent MEMBER accent NOTIFY Changed)

public:
    enum Look
    {
        Ring,           /* in the app: a broken ring of light round it  */
        Square,         /* the app's icon                               */
        Badge,          /* beside the name: a square outline of light   */
        Fan             /* only the blades                              */
    };
    Q_ENUM(Look)

    explicit TrapShackLogoItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    /* In the middle of area */
    static void         Draw(QPainter* painter, const QRectF& area, Look look, const QColor& accent);

signals:
    void                Changed();

private:
    Look                look    = Ring;
    QColor              accent  = QColor(0xE6, 0x00, 0x12);
};
