/*---------------------------------------------------------*\
| TrapShackQuickItems.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackQuickItems.h"
#include "TrapShackPcScene.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"

#include <QFontDatabase>
#include <cmath>
#include <QPainter>
#include <QPixmap>
#include <QImage>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtQml>

/*---------------------------------------------------------*\
| Ambient                                                   |
\*---------------------------------------------------------*/
TrapShackAmbientItem::TrapShackAmbientItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    current = from = target = QColor(0xFF, 0x2A, 0x3D);
    setOpaquePainting(true);

    fade = new QVariantAnimation(this);
    fade->setDuration(700);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::InOutCubic);

    connect(fade, &QVariantAnimation::valueChanged, this, [this](const QVariant& value)
    {
        double t = value.toDouble();
        current = QColor::fromRgbF(from.redF()   + (target.redF()   - from.redF())   * t,
                                   from.greenF() + (target.greenF() - from.greenF()) * t,
                                   from.blueF()  + (target.blueF()  - from.blueF())  * t,
                                   from.alphaF() + (target.alphaF() - from.alphaF()) * t);
        update();
    });
}

void TrapShackAmbientItem::SetGlow(const QColor& color)
{
    if(color == target)
    {
        return;
    }

    from   = current;
    target = color;
    fade->stop();
    fade->start();
    emit GlowChanged();
}

/*---------------------------------------------------------*\
| A fine grain tile: breaks up gradient banding so the      |
| backdrop looks smooth on every screen                     |
\*---------------------------------------------------------*/
static const QImage& GrainTile()
{
    static QImage tile;

    if(tile.isNull())
    {
        tile = QImage(160, 160, QImage::Format_ARGB32_Premultiplied);
        quint32 seed = 0x9E3779B9u;

        for(int y = 0; y < tile.height(); y++)
        {
            QRgb* line = reinterpret_cast<QRgb*>(tile.scanLine(y));
            for(int x = 0; x < tile.width(); x++)
            {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                int a = (int)(seed % 7);                 /* 0..6 of 255 */
                int v = (seed >> 8) & 1 ? 255 : 0;
                line[x] = qPremultiply(qRgba(v, v, v, a));
            }
        }
    }

    return(tile);
}

void TrapShackAmbientItem::paint(QPainter* painter)
{
    QRectF area(0, 0, width(), height());
    qreal  span = qMax(area.width(), area.height());

    painter->fillRect(area, QColor(0x08, 0x08, 0x0B));

    /*-----------------------------------------------------*\
    | The lighting colour, softened toward grey so it reads |
    | as a tint rather than a wash                          |
    \*-----------------------------------------------------*/
    QColor tint = current;
    tint.setRgbF(tint.redF() * 0.75 + 0.06, tint.greenF() * 0.75 + 0.06, tint.blueF() * 0.75 + 0.06, tint.alphaF());

    auto glow = [&](QColor colour, QPointF centre, qreal radius, int alpha)
    {
        QColor inner = colour; inner.setAlpha(qBound(0, (int)(alpha * colour.alphaF()), 255));
        QColor mid   = colour; mid.setAlpha(qBound(0, (int)(alpha * 0.35 * colour.alphaF()), 255));
        QColor outer = colour; outer.setAlpha(0);

        QRadialGradient gradient(centre, radius);
        gradient.setColorAt(0.0, inner);
        gradient.setColorAt(0.45, mid);
        gradient.setColorAt(1.0, outer);
        painter->fillRect(area, gradient);
    };

    glow(tint,                       QPointF(area.width() * 0.82, -area.height() * 0.18), span * 0.62, 34);
    glow(tint,                       QPointF(area.width() * 0.10,  area.height() * 1.15), span * 0.45, 14);
    glow(QColor(255, 255, 255, 255), QPointF(area.width() * 0.45, -area.height() * 0.35), span * 0.55, 6);

    painter->fillRect(area, QBrush(GrainTile()));   /* QImage brush: safe on the render thread */
}

/*---------------------------------------------------------*\
| Effect preview                                            |
\*---------------------------------------------------------*/
TrapShackEffectItem::TrapShackEffectItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(33);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    connect(this, &TrapShackEffectItem::Changed,       this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged,         this, [this]() { UpdateTimer(); });
    UpdateTimer();
}

void TrapShackEffectItem::UpdateTimer()
{
    bool moving = animate && isVisible() && TrapShackGlowPreview::IsAnimated(effect) && effect != EFFECT_OFF;

    if(moving && !timer.isActive())  timer.start();
    if(!moving &&  timer.isActive()) timer.stop();
}

void TrapShackEffectItem::paint(QPainter* painter)
{
    painter->setRenderHint(QPainter::Antialiasing);

    QRectF area(0, 0, width(), height());

    if(effect == EFFECT_OFF)
    {
        QPainterPath shape;
        shape.addRoundedRect(area, radius, radius);
        painter->fillPath(shape, QColor(0x16, 0x16, 0x1C));
        return;
    }

    double t = (animate && TrapShackGlowPreview::IsAnimated(effect)) ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);
    TrapShackGlowPreview::Paint(*painter, area, radius, effect, color, qMax(brightness, 35), speed, t);
}

/*---------------------------------------------------------*\
| Registration                                              |
\*---------------------------------------------------------*/
/*---------------------------------------------------------*\
| Fan                                                       |
\*---------------------------------------------------------*/
TrapShackFanItem::TrapShackFanItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(16);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this]() { Tick(); });
    connect(this, &TrapShackFanItem::Changed, this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged, this, [this]() { UpdateTimer(); });
}

void TrapShackFanItem::UpdateTimer()
{
    bool moving = isVisible() && rpm > 50.0;

    if(moving && !timer.isActive())
    {
        clock.start();
        timer.start();
    }
    else if(!moving && timer.isActive())
    {
        timer.stop();
    }
}

void TrapShackFanItem::Tick()
{
    /*-----------------------------------------------------*\
    | One turn every 1.2 M / rpm ms (2000 rpm = 0.6 s), so  |
    | a new reading changes the speed without a jump        |
    \*-----------------------------------------------------*/
    qreal period  = qBound(260.0, 1200000.0 / qMax(1.0, rpm), 4000.0);
    qreal elapsed = (qreal)clock.restart();

    angle = std::fmod(angle + elapsed * 360.0 / period, 360.0);
    update();
}

void TrapShackFanItem::paint(QPainter* painter)
{
    const qreal size = qMin(width(), height());
    const QPointF centre(width() / 2.0, height() / 2.0);
    const qreal r = size / 2.0;

    painter->setRenderHint(QPainter::Antialiasing, true);

    /* Frame */
    QColor ring = color;
    ring.setAlphaF(0.35);
    painter->setPen(QPen(ring, 1.5));
    painter->setBrush(QColor(255, 255, 255, 8));
    painter->drawEllipse(centre, r - 1.0, r - 1.0);

    /* Blades: swept from the hub out to the rim */
    QPainterPath blade;
    blade.moveTo(-0.05 * size, -0.10 * size);
    blade.quadTo(-0.20 * size, -0.28 * size, -0.10 * size, -0.43 * size);
    blade.quadTo( 0.06 * size, -0.47 * size,  0.18 * size, -0.39 * size);
    blade.quadTo( 0.08 * size, -0.26 * size,  0.06 * size, -0.10 * size);
    blade.closeSubpath();

    QColor fill = color;
    fill.setAlphaF(0.80);
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);

    for(int i = 0; i < blades; i++)
    {
        painter->save();
        painter->translate(centre);
        painter->rotate(angle + i * 360.0 / blades);
        painter->drawPath(blade);
        painter->restore();
    }

    /* Hub */
    QColor hub_line = color;
    hub_line.setAlphaF(0.6);
    painter->setPen(QPen(hub_line, 1.5));
    painter->setBrush(QColor(11, 11, 16));
    painter->drawEllipse(centre, size * 0.13, size * 0.13);
}

void TrapShackQuick::Register()
{
    static bool done = false;
    if(done) return;
    done = true;

    qmlRegisterType<TrapShackAmbientItem>("TrapShack", 1, 0, "Ambient");
    qmlRegisterType<TrapShackEffectItem>("TrapShack",  1, 0, "EffectPreview");
    qmlRegisterType<TrapShackFanItem>("TrapShack",     1, 0, "FanRotor");
    qmlRegisterType<TrapShackPcSceneItem>("TrapShack", 1, 0, "PcScene");

    QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
    QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
}
