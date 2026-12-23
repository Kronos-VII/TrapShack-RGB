/*---------------------------------------------------------*\
| TrapShackWordmark.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackWordmark.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <initializer_list>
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
    const qreal  STRAIGHT_UNDER = 206.0;

    /* TrapShack or RGB in the interface's own letters */
    const QPainterPath& Straight(int which)
    {
        static const auto made = [](const char* text)
        {
            QFont font;
            font.setFamilies({ QStringLiteral("Segoe UI"), QStringLiteral("Inter") });
            font.setWeight(QFont::Bold);
            font.setPixelSize(210);
            QPainterPath path;
            path.addText(0, 0, font, QLatin1String(text));
            path.setFillRule(Qt::WindingFill);
            return(path);
        };
        static const QPainterPath words[] = { made("TrapShack"), made("RGB") };
        return(words[which]);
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

qreal TrapShackWordmarkItem::Shape(Setting setting)
{
    const QRectF whole = setting == OneLine ? NAME.united(INITIALS) : NAME.adjusted(0, 0, 0, UNDER);
    return(whole.width() / whole.height());
}

void TrapShackWordmarkItem::Draw(QPainter* p, const QRectF& area, Setting setting, const QColor& accent)
{
    const bool          upright  = setting == Upright;
    const QPainterPath& name     = upright ? Straight(0) : Name();
    const QPainterPath& initials = upright ? Straight(1) : Initials();
    const QRectF        first    = upright ? QRectF(name.boundingRect().x(), -CAP, name.boundingRect().width(), CAP) : NAME;
    const QRectF        second   = upright ? QRectF(initials.boundingRect().x(), -CAP, initials.boundingRect().width(), CAP) : INITIALS;
    const qreal         under    = upright ? STRAIGHT_UNDER : UNDER;
    const QRectF        whole    = setting == OneLine ? first.united(second) : first.adjusted(0, 0, 0, under);
    const qreal         k        = std::min(area.width() / whole.width(), area.height() / whole.height());
    if(k <= 0.0) return;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(area.center());
    p->scale(k, k);
    p->translate(-whole.center());
    const qreal line = std::clamp(0.7 / k, 1.5, 6.0);       /* a hair of light, whatever the size */
    Letters(p, name, QColor(0xF4, 0xF4, 0xF5), QColor(0xC2, 0xC2, 0xC4), QColor(0x8E, 0x8E, 0x91), QColor(255, 255, 255, 150), line);
    if(setting != OneLine) p->translate(first.center().x() - second.center().x(), under);
    Letters(p, initials, Mixed(accent, 0.08), accent, accent.darker(112), Mixed(accent, 0.35), line);
    p->restore();
}
