/*---------------------------------------------------------*\
| TrapShackQuickItems.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackQuickItems.h"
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
#include <QPixmap>
#include <QImage>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtQml>
#include <QQuickWindow>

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

/*---------------------------------------------------------*\
| Effect swatch                                             |
|                                                           |
|   The effect is sampled along a line, smoothed, lifted    |
|   out of the black, and drawn as a glossy orb (colours    |
|   wrap around it) or a soft light bar. Clean for every    |
|   effect, including ones added later.                     |
\*---------------------------------------------------------*/
TrapShackEffectSwatchItem::TrapShackEffectSwatchItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(50);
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
    const int count = 48;
    QImage strip(count, 6, QImage::Format_ARGB32_Premultiplied);
    strip.fill(Qt::black);

    {
        QPainter p(&strip);
        TrapShackGlowPreview::Paint(p, QRectF(0, 0, count, 6), 0.0, effect, color, qMax(1, brightness), speed, t);
    }

    QVector<QColor> raw(count);
    QColor peak(0, 0, 0);
    for(int i = 0; i < count; i++)
    {
        raw[i] = QColor(strip.pixel(i, 3));
        if(raw[i].valueF() > peak.valueF()) peak = raw[i];
    }

    /* Smooth (wrapping) and lift the dark parts toward the brightest colour */
    QVector<QColor> out(count);
    for(int i = 0; i < count; i++)
    {
        double r = 0, g = 0, b = 0;
        for(int k = -3; k <= 3; k++)
        {
            const QColor& c = raw[(i + k + count) % count];
            r += c.redF(); g += c.greenF(); b += c.blueF();
        }
        r /= 7.0; g /= 7.0; b /= 7.0;
        const double lift = 0.28;
        out[i] = QColor::fromRgbF(r * (1 - lift) + peak.redF() * lift, g * (1 - lift) + peak.greenF() * lift, b * (1 - lift) + peak.blueF() * lift);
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

    if(ring)
    {
        /*-------------------------------------------------*\
        | Ring: an RGB fan's light ring. Pure colour, turning|
        | with the effect, with a soft glow either side      |
        \*-------------------------------------------------*/
        const qreal  size  = qMin(width(), height());
        const QPointF c(width() / 2.0, height() / 2.0);
        const qreal  outer = size / 2.0 - (glow ? size * 0.10 : 0.5);
        const qreal  inner = outer * 0.76;

        if(glow && !off)
        {
            QColor bright = average; bright.setAlphaF(0.55);
            QColor clear  = average; clear.setAlphaF(0.0);
            QRadialGradient halo(c, size / 2.0);
            halo.setColorAt(inner / (size / 2.0) * 0.9, clear);
            halo.setColorAt(outer / (size / 2.0), bright);
            halo.setColorAt(1.0, clear);
            painter->setPen(Qt::NoPen);
            painter->setBrush(halo);
            painter->drawEllipse(c, size / 2.0, size / 2.0);
        }

        QPainterPath band;
        band.setFillRule(Qt::OddEvenFill);
        band.addEllipse(c, outer, outer);
        band.addEllipse(c, inner, inner);

        QConicalGradient conic(c, 90.0 - (timer.isActive() ? std::fmod(t * 60.0, 360.0) : 0.0));
        for(int i = 0; i < samples.size(); i++) conic.setColorAt((qreal)i / samples.size(), samples[i]);
        conic.setColorAt(1.0, samples[0]);
        painter->fillPath(band, conic);

        /* A bright line along the middle of the ring, like a diffuser */
        QPen line(QColor(255, 255, 255, off ? 10 : 60), qMax(1.0, (outer - inner) * 0.18));
        painter->setPen(line);
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(c, (outer + inner) / 2.0, (outer + inner) / 2.0);

        painter->setPen(QPen(QColor(255, 255, 255, 28), 1.0));
        painter->drawEllipse(c, outer - 0.5, outer - 0.5);
    }
    else if(orb)
    {
        /*-------------------------------------------------*\
        | Orb: a soft halo, conic colours, glossy shading    |
        \*-------------------------------------------------*/
        const qreal  size   = qMin(width(), height());
        const QPointF c(width() / 2.0, height() / 2.0);
        const qreal  r      = size / 2.0 - (glow ? size * 0.12 : 0.5);

        if(glow && !off)
        {
            QColor inner = average; inner.setAlphaF(0.45);
            QColor outer = average; outer.setAlphaF(0.0);
            QRadialGradient halo(c, size / 2.0);
            halo.setColorAt(r / (size / 2.0) * 0.82, inner);
            halo.setColorAt(1.0, outer);
            painter->setPen(Qt::NoPen);
            painter->setBrush(halo);
            painter->drawEllipse(c, size / 2.0, size / 2.0);
        }

        QConicalGradient conic(c, 90.0 - (timer.isActive() ? std::fmod(t * 40.0, 360.0) : 0.0));
        for(int i = 0; i < samples.size(); i++) conic.setColorAt((qreal)i / samples.size(), samples[i]);
        conic.setColorAt(1.0, samples[0]);
        painter->setPen(Qt::NoPen);
        painter->setBrush(conic);
        painter->drawEllipse(c, r, r);

        /* Blend the colours toward the middle so it reads as one light */
        QColor mid = average; mid.setAlphaF(0.55);
        QColor clear = average; clear.setAlphaF(0.0);
        QRadialGradient core(c, r);
        core.setColorAt(0.0, mid);
        core.setColorAt(0.75, clear);
        painter->setBrush(core);
        painter->drawEllipse(c, r, r);

        /* Gloss and shade */
        QRadialGradient shade(QPointF(c.x() - r * 0.35, c.y() - r * 0.45), r * 1.55);
        shade.setColorAt(0.0,  QColor(255, 255, 255, 105));
        shade.setColorAt(0.28, QColor(255, 255, 255, 18));
        shade.setColorAt(0.60, QColor(0, 0, 0, 0));
        shade.setColorAt(1.0,  QColor(0, 0, 0, 150));
        painter->setBrush(shade);
        painter->drawEllipse(c, r, r);

        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(QColor(255, 255, 255, 40), 1.0));
        painter->drawEllipse(c, r - 0.5, r - 0.5);
    }
    else
    {
        /*-------------------------------------------------*\
        | Bar: the light as one smooth band, glass on top    |
        \*-------------------------------------------------*/
        QRectF area(0.5, 0.5, width() - 1.0, height() - 1.0);
        QPainterPath shape;
        shape.addRoundedRect(area, corner, corner);

        QLinearGradient band(area.topLeft(), area.topRight());
        for(int i = 0; i < samples.size(); i++) band.setColorAt((qreal)i / (samples.size() - 1), samples[i]);
        painter->fillPath(shape, band);

        QLinearGradient glass(area.topLeft(), area.bottomLeft());
        glass.setColorAt(0.0,  QColor(255, 255, 255, 70));
        glass.setColorAt(0.45, QColor(255, 255, 255, 0));
        glass.setColorAt(1.0,  QColor(0, 0, 0, 90));
        painter->fillPath(shape, glass);

        painter->setPen(QPen(QColor(255, 255, 255, 34), 1.0));
        painter->drawPath(shape);
    }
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

void TrapShackQuick::Register()
{
    static bool done = false;
    if(done) return;
    done = true;

    qmlRegisterType<TrapShackAmbientItem>("TrapShack", 1, 0, "Ambient");
    qmlRegisterType<TrapShackEffectItem>("TrapShack",  1, 0, "EffectPreview");
    qmlRegisterType<TrapShackFanItem>("TrapShack",     1, 0, "FanRotor");
    qmlRegisterType<TrapShackEffectSwatchItem>("TrapShack", 1, 0, "EffectSwatch");
    qmlRegisterType<TrapShackTintedImageItem>("TrapShack", 1, 0, "TintedImage");

    QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
    QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
}
