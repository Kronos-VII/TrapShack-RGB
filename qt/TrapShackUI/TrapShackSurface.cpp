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

    /* Light or shade falling off round the shape, never on it */
    void Around(QPainter* p, const QRectF& r, qreal radius, qreal reach, const QColor& color, qreal strength, qreal down = 0.0)
    {
        const QRectF at = r.translated(0.0, down);
        QPainterPath all;
        all.addRect(r.adjusted(-40, -40, 40, 40));
        p->save();
        p->setClipPath(all.subtracted(Round(r, radius)), Qt::IntersectClip);
        const int steps = 8;
        for(int i = 1; i <= steps; i++)
        {
            const qreal grow = reach * i / steps;
            p->fillPath(Round(at.adjusted(-grow, -grow, grow, grow), radius + grow), Faded(color, strength * 0.22 * (1.0 - (qreal)(i - 1) / steps)));
        }
        p->restore();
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
    if(look != Panel && look != Tile && look != Button && look != Field) emit Changed();
}

void TrapShackSurfaceItem::paint(QPainter* p)
{
    const QRectF r = QRectF(0, 0, width(), height()).adjusted(ROOM + 0.5, ROOM + 0.5, -ROOM - 0.5, -ROOM - 0.5);
    if(r.width() < 2.0 || r.height() < 2.0) return;

    const qreal        round = std::min(radius, std::min(r.width(), r.height()) / 2.0);
    const QPainterPath shape = Round(r, round);
    const QPointF      tl = r.topLeft(), tr = r.topRight(), bl = r.bottomLeft(), br = r.bottomRight();

    p->setRenderHint(QPainter::Antialiasing, true);

    const qreal        w = r.width(), h = r.height();
    const qreal        u = radius / 14.0;        /* how large the interface is drawn: its corners grow with it */

    const auto line = [&](const QBrush& brush, qreal wide = 1.0)
    {
        p->strokePath(shape, QPen(brush, wide));
    };
    /* Metal: lighter at the top, its upper edge catching the light */
    const auto metal = [&](int top, int foot, qreal lift)
    {
        p->fillPath(shape, Between(tl, bl, { { 0.0, QColor(top, top, top) }, { std::min(0.55, 90.0 / h), QColor((top + foot) / 2, (top + foot) / 2, (top + foot) / 2) }, { 1.0, QColor(foot, foot, foot) } }));
        line(Between(tl, bl, { { 0.0, White(0.42 * lift) }, { std::min(0.35, 26.0 / h), White(0.21 * lift) }, { 1.0, White(0.17 * lift) } }));
    };
    const auto pool = [&](const QPointF& at, qreal wide, qreal high, qreal strength)
    {
        p->save();
        p->setClipPath(shape);
        p->translate(at);
        p->scale(1.0, high / wide);
        QRadialGradient light(QPointF(0, 0), wide);
        light.setColorAt(0.0, Faded(accent, strength));
        light.setColorAt(0.35, Faded(accent, strength * 0.42));
        light.setColorAt(0.7, Faded(accent, strength * 0.10));
        light.setColorAt(1.0, Faded(accent, 0.0));
        p->fillRect(QRectF(-wide, -wide, wide * 2.0, wide * 2.0), light);
        p->restore();
    };

    switch(look)
    {
        case Panel:
            metal(0x12, 0x04, hovered ? 1.5 : 1.0);
            break;

        case PanelLit:
        {
            metal(0x12, 0x03, 1.0);
            p->save();
            p->setClipRect(QRectF(r.left() - 12, r.bottom() - 34.0 * u, w + 24, 34.0 * u + 12));
            Around(p, r, round, 7.0, accent, 0.10);
            p->restore();
            pool(bl, 96.0 * u, 52.0 * u, 0.66);
            pool(br, 96.0 * u, 52.0 * u, 0.66);
            pool(QPointF(r.center().x(), r.bottom()), w * 0.55, 16.0 * u, 0.20);
            line(Between(bl - QPointF(0, std::min(h * 0.45, 130.0 * u)), bl, { { 0.0, Faded(accent, 0.0) }, { 1.0, Faded(accent, 0.80) } }), 1.3);
            const qreal ends = std::min(0.3, 110.0 * u / w);
            p->save();
            p->setClipRect(QRectF(r.left() - 2, r.bottom() - round, w + 4, round + 3));
            line(Between(bl, br, { { 0.0, Lit(accent, 0.20, 1.0) }, { ends * 0.5, Lit(accent, 0.36, 1.0) }, { ends, Lit(accent, 0.05, 0.50) }, { 0.5, Faded(accent, 0.18) }, { 1.0 - ends, Lit(accent, 0.05, 0.50) }, { 1.0 - ends * 0.5, Lit(accent, 0.36, 1.0) }, { 1.0, Lit(accent, 0.20, 1.0) } }), 1.8 * u);
            p->restore();
            break;
        }

        case Stat:
        {
            Around(p, r, round, 9.0, accent, 0.13);
            metal(0x0E, 0x05, 1.0);
            p->fillPath(shape, Between(tl, tl + QPointF(std::min(w * 0.62, 190.0 * u), 0), { { 0.0, Faded(accent, 0.30) }, { 0.35, Faded(accent, 0.10) }, { 1.0, Faded(accent, 0.0) } }));
            pool(tl, 104.0 * u, 50.0 * u, 0.86);
            pool(bl, 118.0 * u, 42.0 * u, 0.74);
            pool(QPointF(r.left() + w * 0.72, r.bottom()), w * 0.36, 24.0 * u, 0.80);
            pool(QPointF(r.left() + w * 0.30, r.bottom()), w * 0.36, 17.0 * u, 0.46);
            line(Between(tl, tr, { { 0.0, Lit(accent, 0.24, 0.92) }, { 0.20, Lit(accent, 0.14, 0.62) }, { 0.60, Faded(accent, 0.0) } }), 1.4);
            p->save();
            p->setClipRect(QRectF(r.left() - 2, r.bottom() - round, w + 4, round + 3));
            line(Between(bl, br, { { 0.0, Lit(accent, 0.24, 0.95) }, { 0.45, Lit(accent, 0.08, 0.85) }, { 0.72, Lit(accent, 0.66, 1.0) }, { 0.88, Lit(accent, 0.12, 0.90) }, { 1.0, Lit(accent, 0.14, 0.70) } }), 1.8 * u);
            p->restore();
            break;
        }

        case Card:
            Around(p, r, round, 4.0, Qt::black, 0.6, 1.0);
            metal(0x10, 0x06, hovered ? 1.6 : 0.85);
            pool(QPointF(r.center().x(), r.bottom()), w * 0.42, (hovered ? 34.0 : 22.0) * u, 0.80);
            /* The light at its foot falls a little past it */
            for(int i = 0; i < 5; i++)
            {
                p->fillRect(QRectF(r.left(), r.bottom() + 1.0 + i * 1.6, w, 1.6), Between(bl, br, { { 0.22, Faded(accent, 0.0) }, { 0.5, Faded(accent, 0.34 * (1.0 - i / 5.0)) }, { 0.78, Faded(accent, 0.0) } }));
            }
            p->save();
            p->setClipRect(QRectF(r.left() - 2, r.bottom() - 2, w + 4, 5));
            line(Between(bl, br, { { 0.12, Faded(accent, 0.0) }, { 0.36, Lit(accent, 0.05, 0.85) }, { 0.5, Lit(accent, 0.78, 1.0) }, { 0.64, Lit(accent, 0.05, 0.85) }, { 0.88, Faded(accent, 0.0) } }), 1.8);
            p->restore();
            break;

        case Tile:
        case Button:
            Around(p, r, round, 5.0, Qt::black, 0.5, 1.5);
            metal(pressed ? 0x0C : hovered ? 0x20 : 0x16, pressed ? 0x0A : hovered ? 0x0C : 0x06, hovered ? 1.5 : 0.95);
            break;

        case Field:
            p->fillPath(shape, QColor(0x07, 0x07, 0x07));
            line(White(hovered ? 0.24 : 0.16));
            break;

        case TileOn:
        case RowOn:
        {
            const bool row = look == RowOn;
            Around(p, r, round, 9.0, accent, row ? 0.16 : 0.34);
            p->fillPath(shape, QColor(0x08, 0x05, 0x06));
            p->fillPath(shape, row ? Between(tl, bl, { { 0.0, Faded(accent, 0.30) }, { 0.4, Faded(accent, 0.16) }, { 0.75, Faded(accent, 0.18) }, { 1.0, Faded(accent, 0.46) } })
                                   : Between(tl, bl, { { 0.0, Faded(accent, 0.66) }, { 0.45, Faded(accent, 0.36) }, { 0.8, Faded(accent, 0.34) }, { 1.0, Faded(accent, 0.62) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.40, 0.95) }, { 0.2, Lit(accent, 0.10, 0.85) }, { 0.8, Lit(accent, 0.08, 0.85) }, { 1.0, Lit(accent, 0.28, 1.0) } }), 1.5);
            break;
        }

        case Bright:
        {
            const qreal k = pressed ? 0.82 : hovered ? 1.14 : 1.0;
            Around(p, r, round, 10.0, accent, hovered ? 0.46 : 0.36);
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(accent, 0.98 * k) }, { 0.30, Deep(accent, 0.70 * k) }, { 0.62, Deep(accent, 0.42 * k) }, { 0.82, Deep(accent, 0.45 * k) }, { 1.0, Deep(accent, 0.84 * k) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.70, 1.0) }, { 0.22, Lit(accent, 0.12, 0.8) }, { 0.8, Lit(accent, 0.12, 0.9) }, { 1.0, Lit(accent, 0.52, 1.0) } }), 1.3);
            break;
        }

        case Badge:
            Around(p, r, round, 5.0, Qt::black, 0.5, 2.0);
            p->fillPath(shape, QColor(0x0C, 0x05, 0x06));
            p->fillPath(shape, Between(tl, br, { { 0.0, Faded(accent, 0.56) }, { 0.5, Faded(accent, 0.20) }, { 1.0, Faded(accent, 0.36) } }));
            line(Between(tl, br, { { 0.0, Lit(accent, 0.26, 0.92) }, { 0.5, Lit(accent, 0.12, 0.60) }, { 1.0, Lit(accent, 0.24, 0.85) } }), 1.2);
            break;

        case Frame:
            line(Between(tl, bl, { { 0.0, White(0.26) }, { 0.6, White(0.13) }, { 1.0, White(0.10) } }));
            line(Between(tl, bl, { { 0.35, Faded(accent, 0.0) }, { 1.0, Faded(accent, 0.62) } }));
            p->save();
            p->setClipRect(QRectF(r.left(), r.bottom() - 2, w, 4));
            line(Between(bl, br, { { 0.34, Faded(accent, 0.0) }, { 0.46, Lit(accent, 0.05, 0.9) }, { 0.5, Lit(accent, 0.55, 1.0) }, { 0.54, Lit(accent, 0.05, 0.9) }, { 0.66, Faded(accent, 0.0) } }), 2.0);
            p->restore();
            break;
    }

    if(edge.alpha() > 0) line(edge);
}
