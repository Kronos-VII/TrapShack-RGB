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
#include <QConicalGradient>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPixmap>
#include <QImage>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtQml>
#include <QQuickWindow>
#include <QSGRendererInterface>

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

void TrapShackAmbientItem::paint(QPainter* painter)
{
    QRectF area(0, 0, width(), height());
    qreal  span = qMax(area.width(), area.height());

    painter->fillRect(area, QColor(0x0D, 0x0D, 0x10));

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

    glow(tint,                       QPointF(area.width() * 0.82, -area.height() * 0.18), span * 0.62, 15);
    glow(tint,                       QPointF(area.width() * 0.10,  area.height() * 1.15), span * 0.45, 6);
    glow(QColor(255, 255, 255, 255), QPointF(area.width() * 0.45, -area.height() * 0.35), span * 0.55, 6);

}

/*---------------------------------------------------------*\
| Effect preview                                            |
\*---------------------------------------------------------*/
TrapShackEffectItem::TrapShackEffectItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(16);
    timer.setTimerType(Qt::PreciseTimer);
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

TrapShackTintedImageItem::TrapShackTintedImageItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackTintedImageItem::Changed, this, [this]() { update(); });
}

void TrapShackTintedImageItem::paint(QPainter* painter)
{
    if(source.isEmpty() || width() < 1 || height() < 1)
    {
        return;
    }

    qreal dpr = (window() != nullptr) ? window()->effectiveDevicePixelRatio() : 1.0;
    QSize px(qMax(1, qRound(width() * dpr)), qMax(1, qRound(height() * dpr)));

    if(source != base_source || px != base_size)
    {
        QString path = source.startsWith("qrc:") ? source.mid(3) : source;
        base        = QImage(path).scaled(px, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
        base_source = source;
        base_size   = px;
        base_sat.resize(base.width() * base.height());
        base_val.resize(base.width() * base.height());

        for(int y = 0; y < base.height(); y++)
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(base.constScanLine(y));
            for(int x = 0; x < base.width(); x++)
            {
                float h = 0, sat = 0, v = 0;
                QColor::fromRgb(line[x]).getHsvF(&h, &sat, &v);
                base_sat[y * base.width() + x] = sat;
                base_val[y * base.width() + x] = v;
            }
        }
        tinted_for = QColor();
    }

    if(tinted_for != tint)
    {
        float ah = 0, as = 0, av = 0;
        tint.getHsvF(&ah, &as, &av);
        if(ah < 0) ah = 0;

        tinted = base;
        for(int y = 0; y < tinted.height(); y++)
        {
            QRgb* line = reinterpret_cast<QRgb*>(tinted.scanLine(y));
            for(int x = 0; x < tinted.width(); x++)
            {
                int   i   = y * tinted.width() + x;
                float sat = base_sat[i];
                if(qAlpha(line[x]) == 0 || sat <= 0.18f) continue;

                QColor c = QColor::fromHsvF(ah, qBound(0.0f, sat * as, 1.0f), qBound(0.0f, base_val[i] * (0.85f + 0.15f * av), 1.0f));
                line[x] = qRgba(c.red(), c.green(), c.blue(), qAlpha(line[x]));
            }
        }
        tinted_for = tint;
    }

    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    QSizeF drawn = QSizeF(tinted.size()) / dpr;
    painter->drawImage(QRectF((width() - drawn.width()) / 2.0, (height() - drawn.height()) / 2.0, drawn.width(), drawn.height()), tinted);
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

    qmlRegisterType<TrapShackAmbientItem>("TrapShack", 1, 0, "Ambient");
    qmlRegisterType<TrapShackEffectItem>("TrapShack",  1, 0, "EffectPreview");
    qmlRegisterType<TrapShackFanItem>("TrapShack",     1, 0, "FanRotor");
    qmlRegisterType<TrapShackEffectSwatchItem>("TrapShack", 1, 0, "EffectSwatch");
    qmlRegisterType<TrapShackEffectLogoItem>("TrapShack", 1, 0, "EffectLogo");
    qmlRegisterType<TrapShackTintedImageItem>("TrapShack", 1, 0, "TintedImage");
    qmlRegisterType<TrapShackPcSceneItem>("TrapShack", 1, 0, "PcScene");
    qmlRegisterType<TrapShackShapeClipItem>("TrapShack", 1, 0, "ShapeClip");

    QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
    QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
}
