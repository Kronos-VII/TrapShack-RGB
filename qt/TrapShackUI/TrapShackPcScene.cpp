/*---------------------------------------------------------*\
| TrapShackPcScene.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPcScene.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"

#include <QImage>
#include <QVariantMap>
#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include <QtMath>

TrapShackPcSceneItem::TrapShackPcSceneItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(33);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    connect(this, &TrapShackPcSceneItem::Changed, this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged,    this, [this]() { UpdateTimer(); });
}

void TrapShackPcSceneItem::UpdateTimer()
{
    bool moving = lit && isVisible() && TrapShackGlowPreview::IsAnimated(effect) && effect != EFFECT_OFF;

    if(moving && !timer.isActive())       timer.start();
    else if(!moving && timer.isActive())  timer.stop();
}

/*---------------------------------------------------------*\
| Where everything goes for the current size                |
\*---------------------------------------------------------*/
static QPainterPath Rounded(const QRectF& r, qreal radius)
{
    QPainterPath path;
    path.addRoundedRect(r, radius, radius);
    return(path);
}

static QPainterPath Ring(QPointF c, qreal outer, qreal inner)
{
    QPainterPath path;
    path.addEllipse(c, outer, outer);
    QPainterPath hole;
    hole.addEllipse(c, inner, inner);
    return(path.subtracted(hole));
}

QVector<TrapShackPcSceneItem::Part> TrapShackPcSceneItem::Layout(QRectF* case_out, QRectF* desk_out, QVector<QPointF>* fan_spots, qreal* fan_radius) const
{
    QVector<Part> parts;

    const bool keyboard = Has("keyboard");
    const bool mouse    = Has("mouse") || Has("mousemat");
    const bool headset  = Has("headset");
    const bool desk     = keyboard || mouse || headset;

    const qreal pad  = 14.0;
    const qreal gap  = 36.0;
    const qreal h    = height() - pad * 2.0;
    const qreal room = width() - pad * 2.0;

    /* The case as big as the height allows; the desk beside it, never
       wider than about twice the case; the pair centred */
    qreal cw = qMin(h * 0.78, room * (desk ? 0.42 : 0.9));
    qreal ch = qMin(h, cw / 0.78);
    qreal dw = desk ? qMin(room - cw - gap, cw * 1.9) : 0.0;
    qreal x0 = pad + (room - (cw + (desk ? gap + dw : 0.0))) / 2.0;
    QRectF box(x0, pad + (h - ch) / 2.0, cw, ch);
    *case_out = box;

    auto at = [&](qreal x, qreal y, qreal w, qreal hh) { return(QRectF(box.x() + x * box.width(), box.y() + y * box.height(), w * box.width(), hh * box.height())); };
    auto pt = [&](qreal x, qreal y) { return(QPointF(box.x() + x * box.width(), box.y() + y * box.height())); };
    const qreal unit = box.width();

    /* Motherboard with its edge lighting */
    {
        Part p; p.id = "board"; p.present = Has("board");
        QRectF r = at(0.08, 0.07, 0.62, 0.58);
        p.body  = Rounded(r, unit * 0.02);
        p.light = Rounded(at(0.655, 0.11, 0.022, 0.40), unit * 0.01)
                    .united(Rounded(at(0.14, 0.585, 0.30, 0.018), unit * 0.008));
        parts.append(p);
    }

    /* CPU cooler or AIO pump */
    {
        Part p; p.id = "cooler"; p.present = Has("cooler");
        QPointF c = pt(0.33, 0.25);
        p.body  = QPainterPath(); p.body.addEllipse(c, unit * 0.105, unit * 0.105);
        p.light = Ring(c, unit * 0.095, unit * 0.072);
        parts.append(p);
    }

    /* Memory */
    {
        Part p; p.id = "ram"; p.present = Has("ram");
        int sticks = qBound(2, ram_sticks, 4);
        for(int i = 0; i < 4; i++)
        {
            QRectF stick = at(0.49 + i * 0.038, 0.10, 0.024, 0.33);
            p.body.addRoundedRect(stick, unit * 0.006, unit * 0.006);
            if(i < sticks)
            {
                p.light.addRoundedRect(QRectF(stick.x(), stick.y(), stick.width(), stick.height() * 0.22), unit * 0.006, unit * 0.006);
            }
        }
        parts.append(p);
    }

    /* Graphics card */
    {
        Part p; p.id = "gpu"; p.present = Has("gpu");
        QRectF r = at(0.08, 0.46, 0.66, 0.11);
        p.body  = Rounded(r, unit * 0.014);
        p.light = Rounded(at(0.12, 0.468, 0.44, 0.016), unit * 0.008)
                    .united(Rounded(at(0.62, 0.475, 0.08, 0.08), unit * 0.01));
        parts.append(p);
    }

    /* Case fans down the front */
    {
        bool fans_lit = Has("cooler") || Has("strip") || Has("light") || Has("case");
        Part p; p.id = "fans"; p.present = fans_lit;
        int count = qBound(1, case_fans, 3);
        for(int i = 0; i < 3; i++)
        {
            QPointF c = pt(0.875, 0.20 + i * 0.235);
            p.body.addEllipse(c, unit * 0.095, unit * 0.095);
            if(fan_spots != nullptr && i < count) fan_spots->append(c);
            if(fan_radius != nullptr) *fan_radius = unit * 0.068;
            if(i < count)
            {
                p.light = p.light.united(Ring(c, unit * 0.088, unit * 0.068));
            }
        }
        parts.append(p);
    }

    /* Shroud with a strip along its edge */
    {
        Part p; p.id = "strip"; p.present = Has("strip") || Has("light");
        QRectF r = at(0.04, 0.72, 0.72, 0.24);
        p.body  = Rounded(r, unit * 0.02);
        p.light = Rounded(at(0.05, 0.705, 0.70, 0.016), unit * 0.008);
        parts.append(p);
    }

    /* Desk: headset, keyboard, mouse to the right of the case */
    if(desk)
    {
        QRectF area(box.right() + gap, box.y(), dw, box.height());
        *desk_out = area;

        /* Keyboard plus mouse span the desk: kw * (0.80 + 0.07) + mouse */
        qreal kw = qMin(area.width() / 1.07, area.height() * 1.5);
        qreal kh = kw * 0.27;
        qreal span = kw * 0.87 + kh * 0.62;
        QRectF kb(area.x() + (area.width() - span) / 2.0, area.bottom() - kh - area.height() * 0.06, kw * 0.80, kh);

        if(headset)
        {
            Part p; p.id = "headset"; p.present = true;
            qreal  s = qMin(area.width() * 0.32, area.height() * 0.38);
            QPointF c(area.x() + area.width() * 0.5, area.y() + area.height() * 0.30);
            QPainterPath band;
            band.arcMoveTo(QRectF(c.x() - s * 0.62, c.y() - s * 0.62, s * 1.24, s * 1.24), 180);
            band.arcTo(QRectF(c.x() - s * 0.62, c.y() - s * 0.62, s * 1.24, s * 1.24), 180, -180);
            QPainterPathStroker stroker; stroker.setWidth(s * 0.07); stroker.setCapStyle(Qt::RoundCap);
            p.body = stroker.createStroke(band);
            QRectF left_cup(c.x() - s * 0.74, c.y() - s * 0.05, s * 0.28, s * 0.42);
            QRectF right_cup(c.x() + s * 0.46, c.y() - s * 0.05, s * 0.28, s * 0.42);
            p.body.addRoundedRect(left_cup, s * 0.12, s * 0.12);
            p.body.addRoundedRect(right_cup, s * 0.12, s * 0.12);
            p.light = Ring(left_cup.center(), s * 0.11, s * 0.07).united(Ring(right_cup.center(), s * 0.11, s * 0.07));
            parts.append(p);
        }

        if(keyboard)
        {
            Part p; p.id = "keyboard"; p.present = true;
            p.body = Rounded(kb, kh * 0.10);
            qreal gap = kh * 0.055;
            qreal key = (kb.height() - gap * 6.0) / 5.0;
            int   cols = qMax(8, (int)((kb.width() - gap) / (key + gap)));
            qreal kwid = (kb.width() - gap * (cols + 1)) / cols;

            /* Underglow: the plate between the keys */
            p.light = Rounded(kb.adjusted(gap * 0.6, gap * 0.6, -gap * 0.6, -gap * 0.6), kh * 0.07);

            auto cap = [&](qreal x, qreal y, qreal w)
            {
                QRectF r(x, y, w, key);
                p.caps.addRoundedRect(r, key * 0.18, key * 0.18);
                /* A small lit legend in the middle of each key */
                qreal lw = qMin(w * 0.36, key * 0.36);
                p.glyphs.addRoundedRect(QRectF(r.center().x() - lw / 2.0, r.center().y() - key * 0.05, lw, key * 0.10), key * 0.05, key * 0.05);
            };

            for(int row = 0; row < 5; row++)
            {
                for(int col = 0; col < cols; col++)
                {
                    qreal x = kb.x() + gap + col * (kwid + gap);
                    qreal y = kb.y() + gap + row * (key + gap);
                    if(row == 4 && col > 2 && col < cols - 3)
                    {
                        if(col == 3) cap(x, y, (kwid + gap) * (cols - 6) - gap);
                        continue;
                    }
                    cap(x, y, kwid);
                }
            }
            parts.append(p);
        }

        if(mouse)
        {
            Part p; p.id = "mouse"; p.present = true;
            qreal mw = kh * 0.62, mh = kh * 1.0;
            QRectF m(kb.right() + kw * 0.07, kb.y() + (kb.height() - mh) / 2.0, mw, mh);
            p.body  = Rounded(m, mw * 0.48);
            p.light = Rounded(QRectF(m.center().x() - mw * 0.06, m.y() + mh * 0.14, mw * 0.12, mh * 0.22), mw * 0.06)
                        .united(Rounded(QRectF(m.x() + mw * 0.12, m.bottom() - mh * 0.12, mw * 0.76, mh * 0.05), mw * 0.03));
            parts.append(p);
        }
    }

    return(parts);
}

/*---------------------------------------------------------*\
| Drawing                                                   |
\*---------------------------------------------------------*/
void TrapShackPcSceneItem::paint(QPainter* painter)
{
    QRectF box, desk;
    QVector<Part> parts = Layout(&box, &desk);

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    QRectF scene(0, 0, width(), height());
    double t = (timer.isActive()) ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);
    bool   on = lit && effect != EFFECT_OFF;

    /*-----------------------------------------------------*\
    | The live effect across the whole scene, small: every |
    | lit part samples the bit of it where it sits         |
    \*-----------------------------------------------------*/
    QImage light(96, 54, QImage::Format_ARGB32_Premultiplied);
    light.fill(Qt::black);
    if(on)
    {
        QPainter lp(&light);
        lp.setRenderHint(QPainter::Antialiasing, true);
        TrapShackGlowPreview::Paint(lp, QRectF(0, 0, light.width(), light.height()), 0.0, effect, color, brightness, speed, t);
    }

    QBrush glow_brush(light);
    glow_brush.setTransform(QTransform::fromScale(scene.width() / light.width(), scene.height() / light.height()));

    /* Average colour for the halo */
    QColor average(0, 0, 0);
    if(on)
    {
        QImage tiny = light.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        average = QColor(tiny.pixel(0, 0));
    }

    /* Halo behind the case in the lighting colour */
    if(on)
    {
        QColor inner = average; inner.setAlpha(34);
        QColor outer = average; outer.setAlpha(0);
        QRadialGradient halo(box.center(), box.height() * 0.62);
        halo.setColorAt(0.0, inner);
        halo.setColorAt(1.0, outer);
        painter->fillRect(scene, halo);
    }

    /* Case: dark body, glass side panel */
    painter->setPen(QPen(QColor(255, 255, 255, 34), 1.2));
    painter->setBrush(QColor(10, 10, 14, 235));
    painter->drawRoundedRect(box, box.width() * 0.045, box.width() * 0.045);

    QRectF glass = box.adjusted(box.width() * 0.025, box.width() * 0.025, -box.width() * 0.025, -box.width() * 0.025);
    QLinearGradient sheen(glass.topLeft(), glass.bottomRight());
    sheen.setColorAt(0.0, QColor(255, 255, 255, 16));
    sheen.setColorAt(0.35, QColor(255, 255, 255, 3));
    sheen.setColorAt(1.0, QColor(255, 255, 255, 0));
    painter->setPen(QPen(QColor(255, 255, 255, 18), 1.0));
    painter->setBrush(sheen);
    painter->drawRoundedRect(glass, box.width() * 0.03, box.width() * 0.03);

    for(const Part& part : parts)
    {
        bool hovered = (part.id == hover_part);

        /* Body */
        painter->setPen(QPen(hovered ? QColor(255, 255, 255, 150) : QColor(255, 255, 255, part.present ? 40 : 22), hovered ? 1.6 : 1.0));
        painter->setBrush(QColor(22, 22, 28, part.present ? 255 : 150));
        painter->drawPath(part.body);

        if(part.light.isEmpty())
        {
            continue;
        }

        if(part.present && on)
        {
            if(!part.caps.isEmpty())
            {
                /*---------------------------------*\
                | Per-key board: light glows up     |
                | between dark keycaps, legends lit |
                \*---------------------------------*/
                painter->save();
                painter->setOpacity(0.55);
                painter->fillPath(part.light, glow_brush);
                painter->restore();

                painter->setPen(QPen(glow_brush, 1.1));
                painter->setBrush(QColor(16, 16, 21, 240));
                painter->drawPath(part.caps);
                painter->fillPath(part.glyphs, glow_brush);
                continue;
            }

            /* A tight bloom, then the light itself, kept crisp */
            painter->save();
            painter->setBrush(Qt::NoBrush);
            painter->setOpacity(0.12);
            painter->strokePath(part.light, QPen(glow_brush, box.width() * 0.022, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->setOpacity(0.28);
            painter->strokePath(part.light, QPen(glow_brush, box.width() * 0.008, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->restore();

            painter->fillPath(part.light, glow_brush);

            /* A touch of white at the core reads as brightness */
            painter->save();
            painter->setOpacity(0.12);
            painter->fillPath(part.light, Qt::white);
            painter->restore();
        }
        else if(!part.caps.isEmpty())
        {
            painter->setPen(QPen(QColor(255, 255, 255, 30), 1.0));
            painter->setBrush(QColor(18, 18, 23));
            painter->drawPath(part.caps);
        }
        else
        {
            painter->fillPath(part.light, QColor(255, 255, 255, part.present ? 26 : 12));
        }
    }
}

/*---------------------------------------------------------*\
| Hover and click                                           |
\*---------------------------------------------------------*/
QString TrapShackPcSceneItem::partAt(qreal x, qreal y) const
{
    QRectF box, desk;
    QVector<Part> parts = Layout(&box, &desk);

    for(int i = parts.size() - 1; i >= 0; i--)
    {
        if(parts[i].present && (parts[i].body.contains(QPointF(x, y)) || parts[i].light.contains(QPointF(x, y))))
        {
            return(parts[i].id);
        }
    }

    return(QString());
}

QPointF TrapShackPcSceneItem::partCentre(const QString& id) const
{
    QRectF box, desk;

    for(const Part& part : Layout(&box, &desk))
    {
        if(part.id == id)
        {
            return(part.body.boundingRect().center());
        }
    }

    return(QPointF());
}

QVariantList TrapShackPcSceneItem::fanSpots() const
{
    QRectF           box, desk;
    QVector<QPointF> spots;
    qreal            radius = 0.0;
    QVariantList     list;

    Layout(&box, &desk, &spots, &radius);

    for(const QPointF& spot : spots)
    {
        QVariantMap item;
        item["x"] = spot.x();
        item["y"] = spot.y();
        item["r"] = radius;
        list.append(item);
    }

    return(list);
}

QString TrapShackPcSceneItem::partLabel(const QString& id) const
{
    if(id == "board")    return("Motherboard");
    if(id == "cooler")   return("CPU cooler");
    if(id == "ram")      return("Memory");
    if(id == "gpu")      return("Graphics card");
    if(id == "fans")     return("Case fans");
    if(id == "strip")    return("Light strip");
    if(id == "keyboard") return("Keyboard");
    if(id == "mouse")    return("Mouse");
    if(id == "headset")  return("Headset");
    return(QString());
}
