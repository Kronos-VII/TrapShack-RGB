/*---------------------------------------------------------*\
| TrapShackQuickItems.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackQuickItems.h"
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
    | An orb shows a moment of the effect spread out.       |
    \*-----------------------------------------------------*/
    const int    count  = 48;
    const int    bright = qMax(1, brightness);
    const bool   timed  = (effect == EFFECT_BREATHING) || (effect == EFFECT_FLASH) || (effect == EFFECT_SPECTRUM) || (effect == EFFECT_HEARTBEAT);
    QVector<QColor> raw(count);

    if(timed && ring)
    {
        QColor now = TrapShackGlowPreview::LedColor(effect, color, bright, speed, 0.0, t, 0);
        raw.fill(now);
        return(raw);
    }

    for(int i = 0; i < count; i++)
    {
        double p = (double)i / count;
        if(timed)
        {
            raw[i] = TrapShackGlowPreview::LedColor(effect, color, bright, speed, 0.0, t + p * 5.0, 0);
            continue;
        }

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

/*---------------------------------------------------------*\
| Each colour effect gets its own picture inside the orb,   |
| in your colour with a few of its own touches, so the      |
| effects read apart at a glance on every page              |
\*---------------------------------------------------------*/
namespace
{
    QColor Shift(const QColor& c, int hue_by, double value_by)
    {
        float h = 0, s = 0, v = 0;
        c.getHsvF(&h, &s, &v);
        if(h < 0) h = 0;
        h = std::fmod(h + hue_by / 360.0f + 1.0f, 1.0f);
        return(QColor::fromHsvF(h, s, qBound(0.0, v * value_by, 1.0)));
    }

    QColor Alpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return(c); }

    bool PaintMotif(QPainter* p, const QPointF& c, qreal r, int effect, const QColor& base, double t, bool live)
    {
        QPainterPath disc;
        disc.addEllipse(c, r, r);
        QColor col  = base.valueF() < 0.2 ? QColor(90, 90, 100) : base;
        QColor deep = Shift(col, 0, 0.16);

        p->save();
        p->setClipPath(disc);
        p->setPen(Qt::NoPen);

        switch(effect)
        {
            case EFFECT_BREATHING:
            {
                /* A soft breath: bright in the middle, fading out in rings */
                double k = live ? 0.75 + 0.25 * std::sin(t * 2.2) : 0.9;
                QRadialGradient g(c, r);
                g.setColorAt(0.0, Shift(col, 0, 1.0));
                g.setColorAt(0.45 * k, Alpha(col, 0.85));
                g.setColorAt(1.0, deep);
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), g);
                p->setBrush(Qt::NoBrush);
                for(int i = 1; i <= 2; i++)
                {
                    p->setPen(QPen(Alpha(Shift(col, 8 * i, 1.1), 0.35 / i), qMax(1.0, r * 0.05)));
                    p->drawEllipse(c, r * (0.48 + 0.22 * i) * k, r * (0.48 + 0.22 * i) * k);
                }
                break;
            }

            case EFFECT_FLASH:
            {
                /* A burst: a white-hot core with rays */
                bool lit = !live || std::fmod(t, 0.9) < 0.6;
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), lit ? Shift(col, 0, 0.55) : deep);
                QRadialGradient core(c, r * 0.6);
                core.setColorAt(0.0, lit ? QColor(255, 255, 255) : Shift(col, 0, 0.5));
                core.setColorAt(0.35, lit ? col : Alpha(col, 0.3));
                core.setColorAt(1.0, Alpha(col, 0.0));
                p->setBrush(core);
                p->drawEllipse(c, r * 0.6, r * 0.6);
                if(lit)
                {
                    p->setPen(QPen(Alpha(Shift(col, -12, 1.2), 0.85), qMax(1.0, r * 0.07), Qt::SolidLine, Qt::RoundCap));
                    for(int i = 0; i < 8; i++)
                    {
                        double a = i * 3.14159265358979 / 4.0 + 3.14159265358979 / 8.0;
                        double l = (i % 2) ? 0.62 : 0.86;
                        p->drawLine(QPointF(c.x() + std::cos(a) * r * 0.34, c.y() + std::sin(a) * r * 0.34),
                                    QPointF(c.x() + std::cos(a) * r * l,    c.y() + std::sin(a) * r * l));
                    }
                }
                break;
            }

            case EFFECT_COMET:
            {
                /* A head racing round the rim with a long tail that cools in hue */
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), deep);
                double start = live ? -std::fmod(t * 160.0, 360.0) : 40.0;
                QConicalGradient tail(c, start);
                tail.setColorAt(0.00, QColor(255, 255, 255));
                tail.setColorAt(0.03, col);
                tail.setColorAt(0.30, Alpha(Shift(col, 25, 0.8), 0.55));
                tail.setColorAt(0.55, Alpha(Shift(col, 40, 0.5), 0.0));
                tail.setColorAt(1.00, Alpha(col, 0.0));
                QPainterPath band;
                band.setFillRule(Qt::OddEvenFill);
                band.addEllipse(c, r * 0.92, r * 0.92);
                band.addEllipse(c, r * 0.52, r * 0.52);
                p->fillPath(band, tail);
                double ha = -start * 3.14159265358979 / 180.0;
                QPointF head(c.x() + std::cos(ha) * r * 0.72, c.y() + std::sin(ha) * r * 0.72);
                QRadialGradient glow(head, r * 0.3);
                glow.setColorAt(0.0, QColor(255, 255, 255));
                glow.setColorAt(0.3, col);
                glow.setColorAt(1.0, Alpha(col, 0.0));
                p->setBrush(glow);
                p->drawEllipse(head, r * 0.3, r * 0.3);
                break;
            }

            case EFFECT_STARLIGHT:
            {
                /* A night sky in your colour, with stars that twinkle */
                QRadialGradient sky(c, r);
                sky.setColorAt(0.0, Shift(col, 0, 0.32));
                sky.setColorAt(1.0, Shift(col, 15, 0.08));
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), sky);
                static const double stars[9][3] = { {-0.45,-0.30,1.0}, {0.30,-0.50,0.7}, {0.50,0.10,0.9}, {-0.10,0.45,0.8}, {-0.55,0.25,0.5},
                                                    {0.15,0.05,0.6}, {0.05,-0.15,0.45}, {-0.30,-0.62,0.4}, {0.42,0.52,0.55} };
                for(int i = 0; i < 9; i++)
                {
                    double tw = live ? 0.5 + 0.5 * std::sin(t * (2.0 + i * 0.37) + i) : 0.6 + 0.4 * std::sin(i * 1.7);
                    QPointF sp(c.x() + stars[i][0] * r, c.y() + stars[i][1] * r);
                    double  sr = r * 0.11 * stars[i][2] * (0.6 + 0.6 * tw);
                    QColor  sc = (i % 3 == 0) ? QColor(255, 255, 255) : Shift(col, (i % 2) ? 20 : -20, 1.3);
                    QRadialGradient g(sp, sr * 2.2);
                    g.setColorAt(0.0, Alpha(sc, tw));
                    g.setColorAt(1.0, Alpha(sc, 0.0));
                    p->setBrush(g);
                    p->drawEllipse(sp, sr * 2.2, sr * 2.2);
                    p->setPen(QPen(Alpha(sc, 0.9 * tw), qMax(0.8, r * 0.025)));
                    p->drawLine(QPointF(sp.x() - sr * 1.8, sp.y()), QPointF(sp.x() + sr * 1.8, sp.y()));
                    p->drawLine(QPointF(sp.x(), sp.y() - sr * 1.8), QPointF(sp.x(), sp.y() + sr * 1.8));
                    p->setPen(Qt::NoPen);
                }
                break;
            }

            case EFFECT_HEARTBEAT:
            {
                /* A pulse line across a dark glass */
                QRadialGradient g(c, r);
                g.setColorAt(0.0, Shift(col, 0, 0.42));
                g.setColorAt(1.0, deep);
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), g);
                double shift = live ? std::fmod(t * 0.6, 1.0) : 0.0;
                QPainterPath ecg;
                const double pts[][2] = { {0.0,0}, {0.30,0}, {0.36,-0.12}, {0.42,0}, {0.47,0}, {0.52,0.18}, {0.57,-0.62}, {0.63,0.34}, {0.68,0}, {0.78,-0.10}, {0.85,0}, {1.0,0} };
                for(int i = 0; i < 12; i++)
                {
                    double x = c.x() - r + std::fmod(pts[i][0] + shift, 1.0001) * 2 * r;
                    QPointF q(x, c.y() + pts[i][1] * r);
                    if(i == 0) ecg.moveTo(QPointF(c.x() - r, c.y())), ecg.lineTo(q); else ecg.lineTo(q);
                }
                p->setBrush(Qt::NoBrush);
                p->setPen(QPen(Alpha(col, 0.35), qMax(2.0, r * 0.18), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p->drawPath(ecg);
                p->setPen(QPen(Shift(col, -10, 1.3), qMax(1.2, r * 0.07), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p->drawPath(ecg);
                break;
            }

            case EFFECT_WAVE:
            {
                /* Rolling bands of your colour and a lighter tint of it */
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), Shift(col, 0, 0.35));
                double phase = live ? t * 1.6 : 0.6;
                for(int band = 0; band < 3; band++)
                {
                    QPainterPath w;
                    double y0 = c.y() - r * 0.55 + band * r * 0.55;
                    w.moveTo(c.x() - r, y0);
                    for(int i = 0; i <= 24; i++)
                    {
                        double x = c.x() - r + i * r / 12.0;
                        w.lineTo(x, y0 + std::sin(i * 0.52 + phase + band * 1.3) * r * 0.16);
                    }
                    w.lineTo(c.x() + r, y0 + r * 0.3);
                    w.lineTo(c.x() - r, y0 + r * 0.3);
                    w.closeSubpath();
                    p->setBrush(Alpha(band % 2 ? Shift(col, 18, 1.15) : col, 0.75));
                    p->drawPath(w);
                }
                break;
            }

            case EFFECT_SCANNER:
            {
                /* A beam sweeping side to side across a dark glass */
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), deep);
                double x = c.x() + (live ? std::sin(t * 2.4) : 0.25) * r * 0.65;
                QLinearGradient beam(QPointF(x - r * 0.55, 0), QPointF(x + r * 0.55, 0));
                beam.setColorAt(0.0, Alpha(col, 0.0));
                beam.setColorAt(0.42, Alpha(Shift(col, -15, 1.0), 0.6));
                beam.setColorAt(0.5, QColor(255, 255, 255));
                beam.setColorAt(0.58, Alpha(Shift(col, 15, 1.0), 0.6));
                beam.setColorAt(1.0, Alpha(col, 0.0));
                p->fillRect(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), beam);
                break;
            }

            default:
                p->restore();
                return(false);
        }

        p->restore();
        return(true);
    }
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
            QColor bright = average; bright.setAlphaF(0.55);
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

        QColor shown = color;
        if(brightness < 100)
        {
            shown = Shift(color, 0, 0.35 + 0.65 * brightness / 100.0);
        }

        if(off || !PaintMotif(painter, c, r, effect, shown, TrapShackGlowPreview::Now(), timer.isActive()))
        {
            QConicalGradient conic(c, 90.0);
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
        }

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
    qmlRegisterType<TrapShackTintedImageItem>("TrapShack", 1, 0, "TintedImage");
    qmlRegisterType<TrapShackPcSceneItem>("TrapShack", 1, 0, "PcScene");
    qmlRegisterType<TrapShackShapeClipItem>("TrapShack", 1, 0, "ShapeClip");

    QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
    QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
}
