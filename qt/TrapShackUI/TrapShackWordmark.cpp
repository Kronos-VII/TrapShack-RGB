/*---------------------------------------------------------*\
| TrapShackWordmark.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackWordmark.h"

#include <QLinearGradient>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>

namespace
{
    /*-----------------------------------------------------*\
    | The letters stand upright here, on a line at 0 and    |
    | going up; they lean once they are put together.       |
    | Each outline is its corners and how round each one is |
    \*-----------------------------------------------------*/
    const qreal CAP  = 147.0;
    const qreal LEAN = 0.453;

    struct Corner { qreal x, y, round; };

    void Outline(QPainterPath& path, std::initializer_list<Corner> corners)
    {
        const std::vector<Corner> c(corners);
        const size_t              n = c.size();
        for(size_t i = 0; i < n; i++)
        {
            const QPointF at(c[i].x, -c[i].y), before(c[(i + n - 1) % n].x, -c[(i + n - 1) % n].y), after(c[(i + 1) % n].x, -c[(i + 1) % n].y);
            const QPointF in = before - at, out = after - at;
            const QPointF from = at + in * (c[i].round / std::hypot(in.x(), in.y())), to = at + out * (c[i].round / std::hypot(out.x(), out.y()));
            if(i == 0) path.moveTo(from); else path.lineTo(from);
            if(c[i].round > 0.0) path.cubicTo(from + (at - from) * 0.56, to + (at - to) * 0.56, to);
        }
        path.closeSubpath();
    }

    void SmallA(QPainterPath& path, qreal x)
    {
        Outline(path, { { x + 3, 109, 0 }, { x + 119, 109, 32 }, { x + 119, 0, 0 }, { x, 0, 25 }, { x, 68, 32 }, { x + 83, 68, 0 }, { x + 83, 83, 7 }, { x + 3, 83, 0 } });
        Outline(path, { { x + 26, 26, 9 }, { x + 26, 46, 9 }, { x + 83, 46, 0 }, { x + 83, 26, 7 } });
    }

    QPainterPath Lean(const QPainterPath& upright)
    {
        QPainterPath leaning = QTransform(1, 0, -LEAN, 1, 0, 0).map(upright);
        leaning.setFillRule(Qt::OddEvenFill);
        return(leaning);
    }

    const QPainterPath& Name()
    {
        static const QPainterPath name = []()
        {
            QPainterPath p;
            Outline(p, { { -30, 147, 0 }, { 126, 147, 0 }, { 126, 117, 0 }, { 69, 117, 0 }, { 69, 0, 0 }, { 27, 0, 0 }, { 27, 117, 0 }, { -30, 117, 0 } });                                                    /* T */
            Outline(p, { { 118, 0, 0 }, { 156, 0, 0 }, { 156, 83, 24 }, { 216, 83, 0 }, { 216, 109, 0 }, { 118, 109, 48 } });                                                                                  /* r */
            SmallA(p, 232);
            Outline(p, { { 367, -40, 0 }, { 403, -40, 0 }, { 403, 0, 0 }, { 500, 0, 46 }, { 500, 109, 34 }, { 367, 109, 0 } });                                                                                /* p */
            Outline(p, { { 406, 27, 0 }, { 463, 27, 28 }, { 463, 83, 11 }, { 406, 83, 0 } });
            Outline(p, { { 514, 0, 0 }, { 664, 0, 48 }, { 664, 90, 30 }, { 557, 90, 7 }, { 557, 117, 15 }, { 660, 117, 0 }, { 660, 147, 0 }, { 526, 147, 44 }, { 526, 60, 28 }, { 626, 60, 7 }, { 626, 29, 15 }, { 514, 29, 0 } });     /* S */
            Outline(p, { { 681, 0, 0 }, { 717, 0, 0 }, { 717, 83, 0 }, { 772, 83, 7 }, { 772, 0, 0 }, { 807, 0, 0 }, { 807, 109, 34 }, { 719, 109, 0 }, { 719, 147, 0 }, { 681, 147, 0 } });                   /* h */
            SmallA(p, 832);
            Outline(p, { { 1081, 0, 0 }, { 972, 0, 28 }, { 972, 109, 46 }, { 1082, 109, 0 }, { 1082, 83, 0 }, { 1008, 83, 26 }, { 1008, 27, 9 }, { 1081, 27, 0 } });                                           /* c */
            Outline(p, { { 1098, 147, 0 }, { 1136, 147, 0 }, { 1136, 70, 0 }, { 1180, 109, 0 }, { 1228, 109, 0 }, { 1167, 57, 0 }, { 1230, 0, 0 }, { 1185, 0, 0 }, { 1134, 47, 0 }, { 1134, 0, 0 }, { 1098, 0, 0 } });    /* k */
            return(Lean(p));
        }();
        return(name);
    }

    const QPainterPath& Initials()
    {
        static const QPainterPath initials = []()
        {
            QPainterPath p;
            Outline(p, { { 1298, 147, 0 }, { 1455, 147, 34 }, { 1455, 53, 38 }, { 1410, 53, 0 }, { 1471, 0, 0 }, { 1421, 0, 0 }, { 1348, 62, 0 }, { 1348, 82, 0 }, { 1420, 82, 12 }, { 1420, 117, 7 }, { 1338, 117, 0 }, { 1338, 0, 0 }, { 1298, 0, 0 } });    /* R */
            Outline(p, { { 1645, 147, 0 }, { 1645, 117, 0 }, { 1518, 117, 44 }, { 1518, 30, 9 }, { 1606, 30, 20 }, { 1606, 57, 0 }, { 1555, 57, 0 }, { 1555, 84, 0 }, { 1643, 84, 0 }, { 1643, 0, 52 }, { 1480, 0, 28 }, { 1480, 147, 72 } });              /* G */
            Outline(p, { { 1668, 147, 0 }, { 1829, 147, 30 }, { 1829, 78, 20 }, { 1819, 69, 0 }, { 1834, 60, 14 }, { 1834, 0, 46 }, { 1668, 0, 0 } });                                                         /* B */
            Outline(p, { { 1707, 90, 0 }, { 1707, 117, 0 }, { 1790, 117, 8 }, { 1790, 90, 11 } });
            Outline(p, { { 1707, 27, 0 }, { 1707, 58, 0 }, { 1793, 58, 9 }, { 1793, 27, 20 } });
            return(Lean(p));
        }();
        return(initials);
    }

    const QRectF NAME(23, -CAP, 1254, CAP);             /* as it leans, without the tail of the p */
    const QRectF INITIALS(1298, -CAP, 584, CAP);
    const qreal  UNDER = 206.0;                         /* from one line to the next */

    /*-----------------------------------------------------*\
    | The side bar's own capitals: square, with cut corners |
    | like the slashes beside the titles. 100 high, from a  |
    | line at 0 and going up                                |
    \*-----------------------------------------------------*/
    const qreal TALL = 100.0;

    struct Capital
    {
        qreal                                 wide;
        std::initializer_list<QList<QPointF>> outlines;
    };

    const Capital& Of(char letter)
    {
        static const Capital T = { 92,  { { { 0, 100 }, { 92, 100 }, { 92, 80 }, { 57, 80 }, { 57, 0 }, { 35, 0 }, { 35, 80 }, { 0, 80 } } } };
        static const Capital R = { 96,  { { { 0, 0 }, { 0, 100 }, { 76, 100 }, { 94, 82 }, { 94, 52 }, { 78, 36 }, { 73, 36 }, { 97, 0 }, { 70, 0 }, { 47, 34 }, { 22, 34 }, { 22, 0 } },
                                          { { 22, 54 }, { 22, 80 }, { 66, 80 }, { 72, 74 }, { 72, 60 }, { 66, 54 } } } };
        static const Capital A = { 108, { { { 0, 0 }, { 38, 100 }, { 70, 100 }, { 108, 0 }, { 84, 0 }, { 76, 22 }, { 32, 22 }, { 24, 0 } }, { { 39, 41 }, { 69, 41 }, { 54, 81 } } } };
        static const Capital P = { 90,  { { { 0, 0 }, { 0, 100 }, { 72, 100 }, { 90, 82 }, { 90, 46 }, { 72, 28 }, { 22, 28 }, { 22, 0 } },
                                          { { 22, 48 }, { 22, 80 }, { 62, 80 }, { 68, 74 }, { 68, 54 }, { 62, 48 } } } };
        static const Capital S = { 90,  { { { 0, 0 }, { 72, 0 }, { 90, 18 }, { 90, 42 }, { 72, 60 }, { 28, 60 }, { 22, 66 }, { 22, 74 }, { 28, 80 }, { 87, 80 }, { 87, 100 }, { 18, 100 }, { 0, 82 },
                                            { 0, 58 }, { 18, 40 }, { 62, 40 }, { 68, 34 }, { 68, 26 }, { 62, 20 }, { 0, 20 } } } };
        static const Capital H = { 94,  { { { 0, 0 }, { 0, 100 }, { 22, 100 }, { 22, 60 }, { 72, 60 }, { 72, 100 }, { 94, 100 }, { 94, 0 }, { 72, 0 }, { 72, 40 }, { 22, 40 }, { 22, 0 } } } };
        static const Capital C = { 88,  { { { 88, 100 }, { 18, 100 }, { 0, 82 }, { 0, 18 }, { 18, 0 }, { 88, 0 }, { 88, 20 }, { 28, 20 }, { 22, 26 }, { 22, 74 }, { 28, 80 }, { 88, 80 } } } };
        static const Capital K = { 96,  { { { 0, 0 }, { 0, 100 }, { 22, 100 }, { 22, 60 }, { 34, 60 }, { 66, 100 }, { 94, 100 }, { 54, 51 }, { 96, 0 }, { 67, 0 }, { 34, 40 }, { 22, 40 }, { 22, 0 } } } };
        static const Capital G = { 92,  { { { 92, 100 }, { 18, 100 }, { 0, 82 }, { 0, 18 }, { 18, 0 }, { 92, 0 }, { 92, 56 }, { 48, 56 }, { 48, 38 }, { 70, 38 }, { 70, 20 }, { 28, 20 }, { 22, 26 }, { 22, 74 },
                                            { 28, 80 }, { 92, 80 } } } };
        static const Capital B = { 92,  { { { 0, 0 }, { 0, 100 }, { 72, 100 }, { 88, 84 }, { 88, 62 }, { 80, 52 }, { 92, 42 }, { 92, 18 }, { 74, 0 } },
                                          { { 22, 60 }, { 22, 80 }, { 60, 80 }, { 66, 74 }, { 66, 66 }, { 60, 60 } }, { { 22, 20 }, { 22, 42 }, { 64, 42 }, { 70, 36 }, { 70, 26 }, { 64, 20 } } } };
        switch(letter)
        {
            case 'T': return(T);
            case 'R': return(R);
            case 'A': return(A);
            case 'P': return(P);
            case 'S': return(S);
            case 'H': return(H);
            case 'C': return(C);
            case 'K': return(K);
            case 'G': return(G);
            default:  return(B);
        }
    }

    /* Letters and the room after each one, set by eye */
    QPainterPath Capitals(std::initializer_list<std::pair<char, qreal>> letters)
    {
        QPainterPath path;
        qreal        x = 0.0;
        for(const auto& [letter, room] : letters)
        {
            const Capital& capital = Of(letter);
            for(const QList<QPointF>& outline : capital.outlines)
            {
                QPolygonF corners;
                for(const QPointF& c : outline) corners << QPointF(x + c.x(), -c.y());
                path.addPolygon(corners);
                path.closeSubpath();
            }
            x += capital.wide + room;
        }
        return(path);
    }

    /* TRAPSHACK, and under it RGB between two lines that fade out */
    void DrawUpright(QPainter* p, const QRectF& area, const QColor& accent)
    {
        static const QPainterPath name     = Capitals({ { 'T', 8 }, { 'R', 0 }, { 'A', 4 }, { 'P', 12 }, { 'S', 14 }, { 'H', 6 }, { 'A', 2 }, { 'C', 12 }, { 'K', 0 } });
        static const QPainterPath initials = Capitals({ { 'R', 66 }, { 'G', 66 }, { 'B', 0 } });
        const qreal               small    = 0.72;
        const QRectF              first    = name.boundingRect(), second = initials.boundingRect();
        const QRectF              whole    = first.adjusted(0, 0, 0, 36.0 + TALL * small);
        const qreal               k        = std::min(area.width() / whole.width(), area.height() / whole.height());
        if(k <= 0.0) return;

        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->translate(area.center());
        p->scale(k, k);
        p->translate(-whole.center());

        QLinearGradient silver(0, -TALL, 0, 0);
        silver.setColorAt(0.0, QColor(0xFF, 0xFF, 0xFF));
        silver.setColorAt(1.0, QColor(0xB8, 0xB8, 0xBC));
        p->fillPath(name, silver);

        p->translate(first.center().x(), whole.bottom());
        QColor none = accent;
        none.setAlpha(0);
        const qreal from = second.width() * small / 2.0 + 46.0, to = first.width() / 2.0, thick = std::max(6.0, 1.0 / k);
        for(const qreal side : { -1.0, 1.0 })
        {
            QLinearGradient fading(side * from, 0, side * to, 0);
            fading.setColorAt(0.0, accent);
            fading.setColorAt(1.0, none);
            p->fillRect(QRectF(QPointF(side * from, -(TALL * small + thick) / 2.0), QPointF(side * to, -(TALL * small - thick) / 2.0)).normalized(), fading);
        }

        p->scale(small, small);
        p->translate(-second.center().x(), 0);
        QLinearGradient lit(0, -TALL, 0, 0);
        lit.setColorAt(0.0, accent.lighter(112));
        lit.setColorAt(1.0, accent);
        p->fillPath(initials, lit);
        p->restore();
    }

    QColor Mixed(const QColor& c, qreal white)
    {
        return(QColor::fromRgbF((float)(c.redF() + (1.0 - c.redF()) * white), (float)(c.greenF() + (1.0 - c.greenF()) * white), (float)(c.blueF() + (1.0 - c.blueF()) * white)));
    }

    void Letters(QPainter* p, const QPainterPath& path, const QColor& top, const QColor& middle, const QColor& foot, const QColor& edge, qreal line)
    {
        /* It stands off what is behind it */
        for(int i = 3; i > 0; i--) p->fillPath(path.translated(i * 2.2, i * 3.4), QColor(0, 0, 0, 70));
        QLinearGradient metal(QPointF(0, -CAP), QPointF(0, 0));
        metal.setColorAt(0.00, top);
        metal.setColorAt(0.48, middle);
        metal.setColorAt(1.00, foot);
        p->fillPath(path, metal);
        QLinearGradient light(QPointF(0, -CAP), QPointF(0, 10));
        light.setColorAt(0.0, edge);
        light.setColorAt(1.0, QColor(edge.red(), edge.green(), edge.blue(), edge.alpha() / 3));
        p->save();
        p->setClipPath(path);
        p->strokePath(path, QPen(light, line * 2.0));
        p->restore();
    }
}

TrapShackWordmarkItem::TrapShackWordmarkItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackWordmarkItem::Changed, this, [this]() { Repaint(); });
}

void TrapShackWordmarkItem::paint(QPainter* painter)
{
    Draw(painter, QRectF(0, 0, width(), height()), setting, accent);
}

qreal TrapShackWordmarkItem::Shape()
{
    const QRectF whole = NAME.adjusted(0, 0, 0, UNDER);
    return(whole.width() / whole.height());
}

void TrapShackWordmarkItem::Draw(QPainter* p, const QRectF& area, Setting setting, const QColor& accent)
{
    if(setting == Upright)
    {
        DrawUpright(p, area, accent);
        return;
    }

    const QRectF whole = NAME.adjusted(0, 0, 0, UNDER);
    const qreal  k     = std::min(area.width() / whole.width(), area.height() / whole.height());
    if(k <= 0.0) return;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(area.center());
    p->scale(k, k);
    p->translate(-whole.center());
    const qreal line = std::clamp(0.7 / k, 1.5, 6.0);       /* a hair of light, whatever the size */
    Letters(p, Name(), QColor(0xF4, 0xF4, 0xF5), QColor(0xC2, 0xC2, 0xC4), QColor(0x8E, 0x8E, 0x91), QColor(255, 255, 255, 150), line);
    p->translate(NAME.center().x() - INITIALS.center().x(), UNDER);
    Letters(p, Initials(), Mixed(accent, 0.08), accent, accent.darker(112), Mixed(accent, 0.35), line);
    p->restore();
}
