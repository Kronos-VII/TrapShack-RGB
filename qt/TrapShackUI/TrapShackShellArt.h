/*---------------------------------------------------------*\
| TrapShackShellArt.h                                       |
|                                                           |
|   The angular plates and lines of light the interface is  |
|   dressed in: behind the header, at the foot of the side  |
|   bar, the banner over every page, and behind the picture |
|   of a cooler. The light is worked out once for a size;   |
|   a new accent only colours it again                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPaintedItem.h"

#include <QColor>
#include <QImage>
#include <memory>

class TrapShackShellArtItem : public TrapShackPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(Part   part   MEMBER part   NOTIFY Changed)
    Q_PROPERTY(QColor accent MEMBER accent NOTIFY Changed)
    Q_PROPERTY(qreal  unit   MEMBER unit   NOTIFY Changed)      /* how large everything is drawn: 1 as designed */
    Q_PROPERTY(qreal  radius MEMBER radius NOTIFY Changed)

public:
    enum Part
    {
        Header,
        Side,
        Banner,         /* over a page, the name on it  */
        HomeBanner,     /* the taller one of Overview   */
        Stage           /* behind a cooler              */
    };
    Q_ENUM(Part)

    explicit TrapShackShellArtItem(QQuickItem* parent = nullptr);
    void                paint(QPainter* painter) override;

    struct Light;                       /* what every point is lit by */

signals:
    void                Changed();

private:
    Part                part    = Banner;
    QColor              accent  = QColor(0xE5, 0x09, 0x14);
    qreal               unit    = 1.0;
    qreal               radius  = 0.0;

    std::shared_ptr<const Light> light; /* and what it was worked out for */
    Part                lit_part = Banner;
    qreal               lit_unit = 0.0;
    QImage              picture;
    QColor              lit_accent;
};
