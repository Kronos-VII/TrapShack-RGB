/*---------------------------------------------------------*\
| TrapShackQuickItems.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackQuickItems.h"
#include "TrapShackEffectLogo.h"
#include "TrapShackPcScene.h"
#include "TrapShackTheme.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"

#include <QFontDatabase>
#include <cmath>
#include <QPainter>
#include <QPainterPath>
#include <QtQml>
#include <QQuickWindow>
#include <QSGRendererInterface>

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
    ring.setAlphaF(0.35f);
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
    fill.setAlphaF(0.80f);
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
    hub_line.setAlphaF(0.6f);
    painter->setPen(QPen(hub_line, 1.5));
    painter->setBrush(QColor(11, 11, 16));
    painter->drawEllipse(centre, size * 0.13, size * 0.13);
}

/*---------------------------------------------------------*\
| Effect swatch                                             |
|                                                           |
|   The effect is sampled along a line, smoothed, lifted    |
|   out of the black, and drawn as a ring of light. Clean   |
|   for every effect, including ones added later.           |
\*---------------------------------------------------------*/
TrapShackEffectSwatchItem::TrapShackEffectSwatchItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    /* A frame at the screen's pace while moving: smooth, never stepping */
    timer.setInterval(16);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    connect(this, &TrapShackEffectSwatchItem::Changed, this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged,         this, [this]() { UpdateTimer(); });
}

void TrapShackEffectSwatchItem::UpdateTimer()
{
    bool moving = animate && isVisible() && brightness > 0 && TrapShackGlowPreview::IsAnimated(effect);

    if(moving && !timer.isActive())       timer.start();
    else if(!moving && timer.isActive())  timer.stop();
}

QVector<QColor> TrapShackEffectSwatchItem::Samples(double t) const
{
    /*-----------------------------------------------------*\
    | Colours round the ring, worked out straight from the  |
    | effect (no offscreen drawing), so they can be redrawn |
    | every frame for smooth motion.                        |
    |                                                       |
    | A fan ring shows what the LEDs really do: effects     |
    | that change over time (Color Cycle, Breathing...) are |
    | one colour at a time, and effects that move along the |
    | LEDs (Rainbow, Aurora...) wrap round with no seam.    |
    \*-----------------------------------------------------*/
    const int    count  = 48;
    const int    bright = qMax(1, brightness);
    const bool   timed  = (effect == EFFECT_BREATHING) || (effect == EFFECT_FLASH) || (effect == EFFECT_SPECTRUM) || (effect == EFFECT_HEARTBEAT);
    QVector<QColor> raw(count);

    if(timed)
    {
        QColor now = TrapShackGlowPreview::LedColor(effect, color, bright, speed, 0.0, t, 0);
        raw.fill(now);
        return(raw);
    }

    for(int i = 0; i < count; i++)
    {
        double p = (double)i / count;
        /* Blend toward one lap back near the end, so the last colour meets the first */
        QColor a = TrapShackGlowPreview::LedColor(effect, color, bright, speed, p, t, (unsigned int)i);
        QColor b = TrapShackGlowPreview::LedColor(effect, color, bright, speed, p - 1.0, t, (unsigned int)i);
        double w = p * p * (3.0 - 2.0 * p);
        raw[i] = QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * w, a.greenF() + (b.greenF() - a.greenF()) * w, a.blueF() + (b.blueF() - a.blueF()) * w);
    }

    /*-----------------------------------------------------*\
    | Light smoothing (wrapping), and dark parts lifted a   |
    | little toward the average so it always reads as lit   |
    \*-----------------------------------------------------*/
    double ar = 0, ag = 0, ab = 0;
    for(const QColor& c : raw) { ar += c.redF(); ag += c.greenF(); ab += c.blueF(); }
    ar /= count; ag /= count; ab /= count;

    QVector<QColor> out(count);
    for(int i = 0; i < count; i++)
    {
        const QColor& l = raw[(i + count - 1) % count];
        const QColor& m = raw[i];
        const QColor& r = raw[(i + 1) % count];
        double rr = (l.redF() + 2 * m.redF() + r.redF()) / 4.0;
        double gg = (l.greenF() + 2 * m.greenF() + r.greenF()) / 4.0;
        double bb = (l.blueF() + 2 * m.blueF() + r.blueF()) / 4.0;
        const double lift = 0.18;
        out[i] = QColor::fromRgbF(rr * (1 - lift) + ar * lift, gg * (1 - lift) + ag * lift, bb * (1 - lift) + ab * lift);
    }

    return(out);
}

void TrapShackEffectSwatchItem::paint(QPainter* painter)
{
    painter->setRenderHint(QPainter::Antialiasing, true);

    const bool off   = (brightness <= 0) || (effect == EFFECT_OFF);
    const double t   = timer.isActive() ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);
    QVector<QColor> samples = off ? QVector<QColor>(48, QColor(38, 38, 46)) : Samples(t);

    double ar = 0, ag = 0, ab = 0;
    for(const QColor& c : samples) { ar += c.redF(); ag += c.greenF(); ab += c.blueF(); }
    QColor average = QColor::fromRgbF(ar / samples.size(), ag / samples.size(), ab / samples.size());

    /*-------------------------------------------------*\
    | Ring: an RGB fan's light ring (or the logo's bulb, |
    | open at the bottom). Pure colour turning with the  |
    | effect, rounded ends, a soft glow either side      |
    \*-------------------------------------------------*/
    const qreal   size   = qMin(width(), height());
    const QPointF c(width() / 2.0, height() / 2.0);
    const qreal   outer  = size / 2.0 - (glow ? size * inset : 0.5);
    const qreal   in     = outer * inner;
    const qreal   mid    = (outer + in) / 2.0;
    const qreal   band   = outer - in;
    const qreal   open   = qBound(0.0, gap, 300.0);

    /* The centre line, from the right of the gap round to its left (Qt angles: ccw, 270 = bottom) */
    QPainterPath line;
    QRectF       mid_rect(c.x() - mid, c.y() - mid, mid * 2.0, mid * 2.0);
    if(open > 0.0)
    {
        line.arcMoveTo(mid_rect, 270.0 + open / 2.0);
        line.arcTo(mid_rect, 270.0 + open / 2.0, 360.0 - open);
    }
    else
    {
        line.addEllipse(mid_rect);
    }

    QPainterPathStroker stroker;
    stroker.setWidth(band);
    stroker.setCapStyle(open > 0.0 ? Qt::RoundCap : Qt::FlatCap);
    QPainterPath shape = stroker.createStroke(line);

    if(glow && !off)
    {
        QColor bright = average; bright.setAlphaF(0.55f);
        QColor clear  = average; clear.setAlphaF(0.0);
        QRadialGradient halo(c, size / 2.0);
        halo.setColorAt(in / (size / 2.0) * 0.9, clear);
        halo.setColorAt(mid / (size / 2.0), bright);
        halo.setColorAt(1.0, clear);

        QPainterPathStroker wide;
        wide.setWidth(band + size * inset * 2.0);
        wide.setCapStyle(Qt::RoundCap);
        painter->save();
        painter->setClipPath(wide.createStroke(line));
        painter->setPen(Qt::NoPen);
        painter->setBrush(halo);
        painter->drawEllipse(c, size / 2.0, size / 2.0);
        painter->restore();
    }

    QConicalGradient conic(c, 90.0);
    for(int i = 0; i < samples.size(); i++) conic.setColorAt((qreal)i / samples.size(), samples[i]);
    conic.setColorAt(1.0, samples[0]);
    painter->fillPath(shape, conic);

    /* A bright line along the middle, like a diffuser */
    painter->setPen(QPen(QColor(255, 255, 255, off ? 10 : 55), qMax(1.0, band * 0.16), Qt::SolidLine, Qt::RoundCap));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(line);
}
/*---------------------------------------------------------*\
| Shapes out of view                                        |
\*---------------------------------------------------------*/
void TrapShackShapeClipItem::itemChange(ItemChange change, const ItemChangeData& data)
{
    if(change == ItemSceneChange)
    {
        disconnect(before_drawing);

        if(data.window != nullptr)
        {
            before_drawing = connect(data.window, &QQuickWindow::beforeSynchronizing, this, &TrapShackShapeClipItem::Update, Qt::DirectConnection);
        }
    }

    QQuickItem::itemChange(change, data);
}

void TrapShackShapeClipItem::Update()
{
    QQuickItem* shape = parentItem();

    if(shape == nullptr || window()->rendererInterface()->graphicsApi() != QSGRendererInterface::Software)
    {
        return;
    }

    QRectF in_view = shape->mapRectToScene(shape->boundingRect());

    for(QQuickItem* item = shape->parentItem(); item != nullptr; item = item->parentItem())
    {
        if(item->clip())
        {
            in_view &= item->mapRectToScene(item->clipRect());
        }
    }

    shape->setOpacity(in_view.isEmpty() ? 0.0 : 1.0);
}

void TrapShackQuick::Register()
{
    static bool done = false;
    if(done) return;
    done = true;

    qmlRegisterType<TrapShackFanItem>("TrapShack",     1, 0, "FanRotor");
    qmlRegisterType<TrapShackEffectSwatchItem>("TrapShack", 1, 0, "EffectSwatch");
    qmlRegisterType<TrapShackEffectLogoItem>("TrapShack", 1, 0, "EffectLogo");
    qmlRegisterType<TrapShackPcSceneItem>("TrapShack", 1, 0, "PcScene");
    qmlRegisterType<TrapShackShapeClipItem>("TrapShack", 1, 0, "ShapeClip");

    QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
    QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
}
