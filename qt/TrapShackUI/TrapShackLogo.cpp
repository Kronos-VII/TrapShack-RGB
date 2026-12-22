/*---------------------------------------------------------*\
| TrapShackLogo.cpp                                         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackLogo.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <algorithm>
#include <cmath>

namespace
{
    const int BLADES = 7;

    /* The blade at twelve o'clock, on a disc of radius 1 */
    QPainterPath Blade()
    {
        QPainterPath blade(QPointF(0.18, -0.80));
        blade.cubicTo(0.04, -0.825, -0.14, -0.80, -0.27, -0.735);
        blade.cubicTo(-0.36, -0.68, -0.35, -0.51, -0.28, -0.39);
        blade.cubicTo(-0.21, -0.27, -0.11, -0.18, -0.03, -0.15);
        blade.cubicTo(-0.045, -0.38, 0.03, -0.62, 0.18, -0.80);
        blade.closeSubpath();
        return(blade);
    }

    QColor Mixed(const QColor& c, qreal white)
    {
        return(QColor::fromRgbF((float)(c.redF() + (1.0 - c.redF()) * white), (float)(c.greenF() + (1.0 - c.greenF()) * white), (float)(c.blueF() + (1.0 - c.blueF()) * white)));
    }

    QColor Dark(const QColor& c, qreal part)
    {
        return(QColor::fromRgbF((float)(c.redF() * part), (float)(c.greenF() * part), (float)(c.blueF() * part)));
    }
}

TrapShackLogoItem::TrapShackLogoItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackLogoItem::Changed, this, [this]() { Repaint(); });
}

void TrapShackLogoItem::paint(QPainter* painter)
{
    Draw(painter, QRectF(0, 0, width(), height()), look, accent);
}

void TrapShackLogoItem::Draw(QPainter* p, const QRectF& area, Look look, const QColor& accent)
{
    const qreal side = std::min(area.width(), area.height());

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(area.center());
    p->scale(side / 2.0, side / 2.0);

    qreal disc = 1.0;
    if(look == Square)
    {
        const QRectF square(-0.97, -0.97, 1.94, 1.94);
        QLinearGradient red(QPointF(-0.8, -1), QPointF(0.8, 1));
        red.setColorAt(0.00, Mixed(accent, 0.10));
        red.setColorAt(0.45, Dark(accent, 0.90));
        red.setColorAt(1.00, Dark(accent, 0.52));
        p->setPen(Qt::NoPen);
        p->setBrush(red);
        p->drawRoundedRect(square, 0.46, 0.46);

        QLinearGradient edge(QPointF(0, -1), QPointF(0, 1));
        edge.setColorAt(0.0, Mixed(accent, 0.45));
        edge.setColorAt(0.4, Mixed(accent, 0.05));
        edge.setColorAt(1.0, Dark(accent, 0.75));
        p->setPen(QPen(edge, 0.022));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(square.adjusted(0.011, 0.011, -0.011, -0.011), 0.45, 0.45);
        disc = 0.89;
    }
    else if(look == Badge)
    {
        const QRectF square(-0.92, -0.92, 1.84, 1.84);
        QLinearGradient light(QPointF(0, -1), QPointF(0, 1));
        light.setColorAt(0.0, Mixed(accent, 0.06));
        light.setColorAt(1.0, Dark(accent, 0.90));
        p->setPen(QPen(light, 0.155));
        p->setBrush(QColor(0x04, 0x04, 0x05));
        p->drawRoundedRect(square, 0.52, 0.52);
        disc = 0.80;
    }
    else if(look == Ring)
    {
        disc = 0.82;
        const QRectF round(-0.93, -0.93, 1.86, 1.86);
        QLinearGradient light(QPointF(-0.6, -1), QPointF(0.6, 1));
        light.setColorAt(0.0, Mixed(accent, 0.06));
        light.setColorAt(0.5, Dark(accent, 0.62));
        light.setColorAt(1.0, Dark(accent, 0.92));
        p->setPen(QPen(light, 0.105, Qt::SolidLine, Qt::FlatCap));
        for(int i = 0; i < 4; i++) p->drawArc(round, (6 + i * 90) * 16, 78 * 16);
    }

    if(look != Fan && look != Badge)
    {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0x05, 0x05, 0x07));
        p->drawEllipse(QPointF(0, 0), disc, disc);
    }

    QLinearGradient white(QPointF(0, -1), QPointF(0, 1));
    white.setColorAt(0.0, look == Fan ? accent : QColor(0xFF, 0xFF, 0xFF));
    white.setColorAt(1.0, look == Fan ? accent : QColor(0xB4, 0xB5, 0xB8));
    QPainterPath       fan;
    const QPainterPath blade = Blade();
    for(int i = 0; i < BLADES; i++) fan.addPath(QTransform().rotate(i * 360.0 / BLADES).map(blade));
    p->scale(disc * 1.03, disc * 1.03);
    p->fillPath(fan, white);
    p->restore();
}
