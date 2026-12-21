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
        line(Between(tl, br, { { 0.0, White(0.20 * strength) }, { 0.3, White(0.12 * strength) }, { 0.75, White(0.095 * strength) }, { 1.0, White(0.13 * strength) } }));
    };

    switch(look)
    {
        case Panel:
        case Solid:
        case Stat:
        case Scene:
            Around(p, r, round, 11.0, Qt::black, 0.60, 3.0);
            /* Graphite, a breath of what is behind it showing through, a little lighter toward the top */
            p->fillPath(shape, look == Solid ? QColor(0x13, 0x15, 0x1A) : QColor(0x13, 0x15, 0x1A, 0xD8));
            p->fillPath(shape, Between(tl, bl, { { 0.0, White(0.026) }, { 0.35, White(0.006) }, { 1.0, White(0.0) } }));
            if(look == Scene)
            {
                p->save();
                p->setClipPath(shape);
                const qreal w = r.width(), h = r.height();
                Streak(p, r, QPointF(r.left(), r.top() + h * 0.48), QPointF(r.left() + w * 0.30, r.top()), h * 0.42, accent, 0.42);
                Streak(p, r, QPointF(r.right(), r.top() + h * 0.64), QPointF(r.right() - w * 0.24, r.bottom()), h * 0.50, accent, 0.50);
                p->restore();
            }
            glass(hovered ? 1.6 : 1.0);
            if(look == Stat)
            {
                QRadialGradient corner(tl, std::min(r.width() * 0.45, 110.0));
                corner.setColorAt(0.0, Faded(accent, 0.26));
                corner.setColorAt(0.4, Faded(accent, 0.09));
                corner.setColorAt(1.0, Faded(accent, 0.0));
                p->fillPath(shape, corner);
                line(Between(tl, tl + QPointF(r.width() * 0.40, 0), { { 0.0, Lit(accent, 0.08, 0.85) }, { 0.16, Lit(accent, 0.08, 0.45) }, { 1.0, Faded(accent, 0.0) } }), 1.2);
            }
            break;

        case Tile:
        case Button:
        case Field:
        {
            /* Buttons stand out of a panel, fields sink into it */
            if(look != Field) Around(p, r, round, 5.0, Qt::black, 0.32, 1.5);
            const QColor body = look == Button ? QColor(0x1C, 0x1F, 0x25) : look == Field ? QColor(0x0F, 0x11, 0x15) : QColor(0x18, 0x1A, 0x20);
            p->fillPath(shape, body);
            p->fillPath(shape, pressed ? QBrush(QColor(0, 0, 0, 0x30)) : QBrush(Between(tl, bl, { { 0.0, White(look == Field ? 0.0 : hovered ? 0.060 : 0.022) }, { 1.0, White(hovered ? 0.030 : 0.0) } })));
            line(Between(tl, bl, { { 0.0, White(hovered ? 0.24 : 0.14) }, { 1.0, White(hovered ? 0.17 : 0.09) } }));
            break;
        }

        case TileOn:
            Around(p, r, round, 7.0, accent, 0.14);
            p->fillPath(shape, QColor(0x18, 0x1A, 0x20));
            p->fillPath(shape, Between(tl, bl, { { 0.0, Faded(accent, 0.26) }, { 1.0, Faded(accent, 0.12) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.10, 0.95) }, { 1.0, Lit(accent, 0.04, 0.80) } }), 1.4);
            break;

        case Active:
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(accent, 0.60) }, { 1.0, Deep(accent, 0.44) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.18, 0.85) }, { 1.0, Lit(accent, 0.06, 0.60) } }));
            break;

        case Primary:
        {
            const qreal k = pressed ? 0.85 : hovered ? 1.15 : 1.0;
            Around(p, r, round, 7.0, accent, hovered ? 0.20 : 0.08);
            p->fillPath(shape, Between(tl, bl, { { 0.0, Deep(accent, 0.82 * k) }, { 1.0, Deep(accent, 0.68 * k) } }));
            line(Between(tl, bl, { { 0.0, Lit(accent, 0.28, 0.80) }, { 1.0, Lit(accent, 0.08, 0.60) } }));
            break;
        }

        case Nav:
            p->fillPath(shape, Between(tl, tr, { { 0.0, Faded(accent, 0.46) }, { 0.5, Faded(accent, 0.22) }, { 1.0, Faded(accent, 0.07) } }));
            line(Between(tl, tr, { { 0.0, Lit(accent, 0.10, 0.55) }, { 1.0, Lit(accent, 0.10, 0.10) } }));
            break;

        case Frame:
            line(White(0.13));
            line(Between(bl, bl + QPointF(r.height() * 0.30, -r.height() * 0.30), { { 0.0, Faded(accent, 0.50) }, { 1.0, Faded(accent, 0.0) } }));
            break;
    }

    if(edge.alpha() > 0) line(edge);
}
