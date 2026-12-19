/*---------------------------------------------------------*\
| TrapShackSurface.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackSurface.h"

#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace
{
    QColor Faded(QColor color, qreal alpha)
    {
        color.setAlphaF((float)std::clamp(alpha, 0.0, 1.0));
        return(color);
    }

    QColor White(qreal alpha)
    {
        return(Faded(QColor(255, 255, 255), alpha));
    }

    /* The accent at part of its strength, solid */
    QColor Deep(const QColor& c, qreal part)
    {
        return(QColor::fromRgbF((float)(c.redF() * part), (float)(c.greenF() * part), (float)(c.blueF() * part)));
    }

    /* The accent with some white in it: a lit edge */
    QColor Lit(const QColor& c, qreal white, qreal alpha)
    {
        return(QColor::fromRgbF((float)(c.redF() + (1.0 - c.redF()) * white), (float)(c.greenF() + (1.0 - c.greenF()) * white),
                                (float)(c.blueF() + (1.0 - c.blueF()) * white), (float)alpha));
    }

    QLinearGradient Between(const QPointF& from, const QPointF& to, std::initializer_list<std::pair<qreal, QColor>> stops)
    {
        QLinearGradient gradient(from, to);
        for(const auto& stop : stops) gradient.setColorAt(stop.first, stop.second);
        return(gradient);
    }

    QPainterPath Round(const QRectF& r, qreal radius)
    {
        QPainterPath path;
        path.addRoundedRect(r, radius, radius);
        return(path);
    }

    /* Light or shade falling off round the shape, never on it; part of it
       can be all that throws any */
    void Around(QPainter* p, const QRectF& r, qreal radius, qreal reach, const QColor& color, qreal strength, qreal down = 0.0, qreal part = 1.0)
    {
        const QRectF at = QRectF(r.topLeft(), QSizeF(r.width() * part, r.height())).translated(0.0, down);
        QPainterPath all;
        all.addRect(r.adjusted(-40, -40, 40, 40));
        p->save();
        p->setClipPath(all.subtracted(Round(r, radius)));
        const int steps = 8;
        for(int i = 1; i <= steps; i++)
        {
            const qreal grow = reach * i / steps;
            p->fillPath(Round(at.adjusted(-grow, -grow, grow, grow), radius + grow), Faded(color, strength * 0.22 * (1.0 - (qreal)(i - 1) / steps)));
        }
        p->restore();
    }

    /* A fine bright line with light spilling off it to one side, all of it
       gone by its far end */
    void Streak(QPainter* p, const QRectF& area, const QPointF& from, const QPointF& to, qreal spill, const QColor& color, qreal strength)
    {
        const QPointF along = to - from;
        const qreal   length = std::hypot(along.x(), along.y());
        const QPointF off(along.y() / length * spill, -along.x() / length * spill);

        QImage layer((area.size() / 2.0).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        QPainter l(&layer);
        l.setRenderHint(QPainter::Antialiasing, true);
        l.scale(layer.width() / area.width(), layer.height() / area.height());
        l.translate(-area.topLeft());
        QPainterPath side(from - along);
        side.lineTo(to);
        side.lineTo(to + off);
        side.lineTo(from - along + off);
        side.closeSubpath();
        l.fillPath(side, Between(from, from + off, { { 0.0, Faded(color, 0.62) }, { 0.12, Faded(color, 0.34) }, { 0.45, Faded(color, 0.10) }, { 1.0, Faded(color, 0.0) } }));
        l.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        l.fillRect(area, Between(from, to, { { 0.0, Faded(Qt::black, strength) }, { 0.4, Faded(Qt::black, strength * 0.6) }, { 1.0, Faded(Qt::black, 0.0) } }));
        l.end();
        p->setRenderHint(QPainter::SmoothPixmapTransform, true);
        p->drawImage(area, layer);
        p->setPen(QPen(QBrush(Between(from, to, { { 0.0, Lit(color, 0.2, 0.85 * strength) }, { 1.0, Lit(color, 0.2, 0.0) } })), 1.2));
        p->drawLine(from, to);
    }
}

TrapShackSurfaceItem::TrapShackSurfaceItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackSurfaceItem::Changed, this, [this]() { Repaint(); });
}

/* Most of them show nothing of the accent, so a changing one costs them nothing */
void TrapShackSurfaceItem::SetAccent(const QColor& color)
{
    if(color == accent) return;
    accent = color;
    if(look != Panel && look != Solid && look != Tile && look != Button && look != Field) emit Changed();
}

void TrapShackSurfaceItem::paint(QPainter* p)
{
    const QRectF r = QRectF(0, 0, width(), height()).adjusted(ROOM + 0.5, ROOM + 0.5, -ROOM - 0.5, -ROOM - 0.5);
    if(r.width() < 2.0 || r.height() < 2.0) return;

    const qreal        round = std::min(radius, std::min(r.width(), r.height()) / 2.0);
    const QPainterPath shape = Round(r, round);
    const QPointF      tl = r.topLeft(), tr = r.topRight(), bl = r.bottomLeft(), br = r.bottomRight();

    p->setRenderHint(QPainter::Antialiasing, true);

    const auto line = [&](const QBrush& brush, qreal wide = 1.0)
    {
        p->strokePath(shape, QPen(brush, wide));
    };
    /* Light catches the top left corner and, less, the bottom right one */
    const auto glass = [&](qreal strength)
    {
        line(Between(tl, br, { { 0.0, White(0.36 * strength) }, { 0.25, White(0.19 * strength) }, { 0.72, White(0.13 * strength) }, { 1.0, White(0.25 * strength) } }));
    };

    switch(look)
    {
        case Panel:
        case Solid:
        case Stat:
        case Scene:
            Around(p, r, round, 11.0, Qt::black, 0.85, 3.0);
            if(look == Stat) Around(p, r, round, 9.0, accent, 0.10, 0.0, 0.3);
            /* Darker in the middle than at its edges, like the light in thick glass */
            p->fillPath(shape, look == Solid ? QColor(0x0D, 0x0E, 0x12) : QColor(0x06, 0x07, 0x0A, 0x80));
            p->fillPath(shape, Between(tl, bl, { { 0.0, White(0.046) }, { 0.22, White(0.016) }, { 0.60, White(0.004) }, { 1.0, White(0.018) } }));
            p->fillPath(shape, Between(tl, QPointF(r.left() + std::min(r.width(), r.height() * 1.6), r.bottom()), { { 0.0, White(0.040) }, { 0.38, White(0.0) } }));
            if(look == Scene)
            {
                p->save();
                p->setClipPath(shape);
                const qreal w = r.width(), h = r.height();
                Streak(p, r, QPointF(r.left(), r.top() + h * 0.48), QPointF(r.left() + w * 0.30, r.top()), h * 0.42, accent, 0.80);
                Streak(p, r, QPointF(r.right(), r.top() + h * 0.64), QPointF(r.right() - w * 0.24, r.bottom()), h * 0.50, accent, 0.95);
                p->restore();
            }
            glass(hovered ? 1.6 : 1.0);
            if(look == Stat)
            {
                const qreal reach = std::min(r.width() * 0.22, 54.0);
                p->fillPath(shape, Between(tl, tl + QPointF(reach, 0), { { 0.0, Faded(accent, 0.34) }, { 0.35, Faded(accent, 0.12) }, { 1.0, Faded(accent, 0.0) } }));
                QRadialGradient corner(tl, reach * 1.9);
                corner.setColorAt(0.0, Faded(accent, 0.42));
                corner.setColorAt(0.4, Faded(accent, 0.14));
                corner.setColorAt(1.0, Faded(accent, 0.0));
                p->fillPath(shape, corner);
                line(Between(tl, tl + QPointF(r.width() * 0.36, 0), { { 0.0, Lit(accent, 0.12, 1.0) }, { 0.14, Lit(accent, 0.10, 0.70) }, { 1.0, Faded(accent, 0.0) } }), 1.4);
                p->setPen(QPen(QBrush(Between(tl, tr, { { 0.10, White(0.0) }, { 0.55, White(0.30) }, { 1.0, White(0.0) } })), 1.0));
                p->drawLine(tl + QPointF(round, 0), tr - QPointF(round, 0));
            }
            break;

        case Tile:
        case Button:
        case Field:
        {
            Around(p, r, round, 6.0, Qt::black, 0.55, 2.0);
            const qreal up  = hovered ? 0.035 : 0.0;
            const qreal top = (look == Button ? 0.105 : look == Field ? 0.060 : 0.056) + up;
            const qreal low = (look == Button ? 0.040 : look == Field ? 0.028 : 0.014) + up;
            p->fillPath(shape, QColor(0x05, 0x06, 0x09, look == Tile ? 0x50 : 0x78));
            p->fillPath(shape, Between(tl, bl, { { 0.0, White(top) }, { 0.45, White((top + low) * 0.42) }, { 1.0, White(low) } }));
            line(Between(tl, br, { { 0.0, White(hovered ? 0.42 : 0.28) }, { 0.5, White(hovered ? 0.24 : 0.14) }, { 1.0, White(hovered ? 0.32 : 0.20) } }));
            break;
        }

        case TileOn:
            Around(p, r, round, 10.0, accent, 0.36);
            p->fillPath(shape, QColor(0x14, 0x0A, 0x0E));
            p->fillPath(shape, Between(tl, bl, { { 0.0, Faded(accent, 0.46) }, { 0.45, Faded(accent, 0.16) }, { 1.0, Faded(accent, 0.12) } }));
            p->fillPath(shape, Between(tl, tr, { { 0.0, Faded(accent, 0.22) }, { 0.25, Faded(accent, 0.0) }, { 0.75, Faded(accent, 0.0) }, { 1.0, Faded(accent, 0.22) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.16, 1.0) }, { 1.0, Lit(accent, 0.04, 1.0) } }), 1.8);
            break;

        case Active:
            Around(p, r, round, 8.0, accent, 0.26);
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(accent, 0.60) }, { 0.30, Deep(accent, 0.46) }, { 0.65, Deep(accent, 0.38) }, { 1.0, Deep(accent, 0.46) } }));
            p->fillPath(shape, Between(tl, tr, { { 0.0, Faded(accent, 0.18) }, { 0.5, Faded(accent, 0.0) }, { 1.0, Faded(accent, 0.14) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.22, 0.95) }, { 0.5, Lit(accent, 0.05, 0.75) }, { 1.0, Lit(accent, 0.14, 0.90) } }), 1.2);
            break;

        case Primary:
        {
            const qreal k = pressed ? 0.85 : hovered ? 1.18 : 1.0;
            Around(p, r, round, 9.0, accent, hovered ? 0.40 : 0.24);
            p->fillPath(shape, Between(tl, br, { { 0.0, Deep(accent, std::min(1.0, 0.82 * k)) }, { 0.45, Deep(accent, 0.64 * k) }, { 1.0, Deep(accent, 0.46 * k) } }));
            p->fillPath(shape, Between(tl, bl, { { 0.0, White(0.08) }, { 0.4, White(0.0) }, { 1.0, Faded(Qt::black, 0.10) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.34, 0.90) }, { 0.5, Lit(accent, 0.10, 0.70) }, { 1.0, Lit(accent, 0.20, 0.75) } }), 1.1);
            break;
        }

        case Nav:
            Around(p, r, round, 9.0, accent, 0.15, 0.0, 0.45);
            p->fillPath(shape, QColor(0x14, 0x0C, 0x10));
            p->fillPath(shape, Between(tl, tr, { { 0.0, Deep(accent, 0.76) }, { 0.28, Deep(accent, 0.56) }, { 0.70, Faded(Deep(accent, 0.40), 0.62) }, { 1.0, Faded(Deep(accent, 0.30), 0.35) } }));
            line(Between(tl, tr, { { 0.0, Lit(accent, 0.20, 0.95) }, { 0.5, Lit(accent, 0.08, 0.60) }, { 1.0, Lit(accent, 0.08, 0.28) } }), 1.1);
            break;

        case Frame:
            /* Light bleeding in from the edge, then the edge itself */
            for(int i = 1; i <= 7; i++)
            {
                p->strokePath(Round(r.adjusted(i, i, -i, -i), std::max(0.0, round - i)), QPen(Faded(accent, 0.10 * std::pow(1.0 - i / 8.0, 2.0)), 1.4));
            }
            line(Between(tl, br, { { 0.0, Lit(accent, 0.62, 0.85) }, { 0.5, Lit(accent, 0.38, 0.62) }, { 1.0, Lit(accent, 0.42, 0.90) } }), 1.5);
            break;
    }

    if(edge.alpha() > 0) line(edge);
}
