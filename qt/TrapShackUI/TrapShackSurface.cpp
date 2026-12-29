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

    /* How light it looks, 0 to 1, as text contrast is measured */
    qreal Luminance(const QColor& c)
    {
        const auto part = [](qreal v) { return(v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4)); };
        return(0.2126 * part(c.redF()) + 0.7152 * part(c.greenF()) + 0.0722 * part(c.blueF()));
    }

    /* The accent as a ground for white words: deep enough to read them on, whatever the accent */
    QColor Ground(const QColor& accent)
    {
        qreal part = 0.72;
        while(part > 0.3 && Luminance(Deep(accent, part)) > 0.14) part -= 0.02;
        return(Deep(accent, part));
    }

    /* The shadow under it, falling off round the shape, never on it */
    void Shadow(QPainter* p, const QRectF& r, qreal radius, qreal reach, qreal strength, qreal down)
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
            p->fillPath(Round(at.adjusted(-grow, -grow, grow, grow), radius + grow), Faded(Qt::black, strength * 0.22 * (1.0 - (qreal)(i - 1) / steps)));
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
    if(look != Panel && look != Tile && look != Button && look != Field && look != Frame && look != Dashed) emit Changed();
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
    /* A faint light along the foot: a little on the metal, a little more on its edge */
    const auto foot = [&](qreal strength, qreal high)
    {
        p->save();
        p->setClipPath(shape);
        p->translate(r.center().x(), r.bottom());
        p->scale(1.0, high / (w * 0.5));
        QRadialGradient light(QPointF(0, 0), w * 0.5);
        light.setColorAt(0.0, Faded(accent, strength));
        light.setColorAt(0.5, Faded(accent, strength * 0.35));
        light.setColorAt(1.0, Faded(accent, 0.0));
        p->fillRect(QRectF(-w * 0.5, -w * 0.5, w, w), light);
        p->restore();
        p->save();
        p->setClipRect(QRectF(r.left() - 2, r.bottom() - 2, w + 4, 5));
        line(Between(bl, br, { { 0.2, Faded(accent, 0.0) }, { 0.5, Lit(accent, 0.72, 0.40 + strength) }, { 0.8, Faded(accent, 0.0) } }));
        p->restore();
    };

    switch(look)
    {
        case Panel:
            metal(0x12, 0x04, hovered ? 1.5 : 1.0);
            break;

        case PanelLit:
            metal(0x11, 0x04, hovered ? 1.5 : 1.0);
            foot(0.12, 26.0 * u);
            break;

        case Card:
            Shadow(p, r, round, 4.0, 0.6, 1.0);
            metal(0x10, 0x06, hovered ? 1.6 : 0.85);
            foot(hovered ? 0.24 : 0.14, 22.0 * u);
            break;

        case Tile:
        case Button:
            Shadow(p, r, round, 5.0, 0.5, 1.5);
            metal(pressed ? 0x0C : hovered ? 0x20 : 0x16, pressed ? 0x0A : hovered ? 0x0C : 0x06, hovered ? 1.5 : 0.95);
            break;

        case Field:
            p->fillPath(shape, QColor(0x07, 0x07, 0x07));
            line(White(hovered ? 0.24 : 0.16));
            break;

        case TileOn:
        {
            const QColor on = hovered ? Ground(accent).lighter(110) : Ground(accent);
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(on, 0.86) }, { 1.0, Deep(on, 0.43) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.35, 0.60) }, { 0.3, Lit(accent, 0.08, 0.50) }, { 1.0, Lit(accent, 0.12, 0.55) } }));
            break;
        }

        case RowOn:
            p->fillPath(shape, QColor(0x0B, 0x0A, 0x0A));
            p->fillPath(shape, Faded(accent, hovered ? 0.09 : 0.04));
            line(Lit(accent, 0.12, hovered ? 0.85 : 0.65));
            break;

        case Bright:
        {
            const qreal  k  = pressed ? 0.82 : hovered ? 1.12 : 1.0;
            const QColor on = Ground(accent);
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(on, k) }, { 0.30, Deep(on, 0.75 * k) }, { 0.62, Deep(on, 0.47 * k) }, { 0.82, Deep(on, 0.48 * k) }, { 1.0, Deep(on, 0.80 * k) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.55, 0.62) }, { 0.22, Lit(accent, 0.12, 0.45) }, { 0.8, Lit(accent, 0.12, 0.50) }, { 1.0, Lit(accent, 0.35, 0.62) } }));
            break;
        }

        case Badge:
            p->fillPath(shape, QColor(0x0C, 0x07, 0x08));
            p->fillPath(shape, Between(tl, br, { { 0.0, Faded(accent, 0.28) }, { 0.5, Faded(accent, 0.13) }, { 1.0, Faded(accent, 0.17) } }));
            line(Between(tl, br, { { 0.0, Lit(accent, 0.26, 0.55) }, { 0.5, Lit(accent, 0.12, 0.34) }, { 1.0, Lit(accent, 0.24, 0.45) } }));
            break;

        case Dashed:
        {
            QPen pen(White(0.85), 1.0);
            pen.setDashPattern({ 5.0, 3.0 });
            p->strokePath(shape, pen);
            break;
        }

        case Frame:
            line(Between(tl, bl, { { 0.0, White(0.26) }, { 0.6, White(0.13) }, { 1.0, White(0.10) } }));
            break;
    }

    if(edge.alpha() > 0) line(edge);
}
