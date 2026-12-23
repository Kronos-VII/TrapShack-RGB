/*---------------------------------------------------------*\
| TrapShackEffectLogo.cpp                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackEffectLogo.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"

#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <cmath>
#include <initializer_list>

namespace
{
    const double PI   = 3.14159265358979;
    const double THIN = 0.085;                  /* every line, in units of the symbol's radius */

    using Pair = TrapShackEffectLogoItem::Pair;

    QColor Faded(QColor c, double alpha)
    {
        c.setAlphaF((float)qBound(0.0, alpha, 1.0));
        return(c);
    }

    /* The two colours a symbol runs between: a scene's own, or yours and a lighter one */
    Pair Colours(int effect, const QColor& color)
    {
        switch(effect)
        {
            case EFFECT_SPECTRUM:       return(Pair { QColor("#FF5C7A"), QColor("#4CC9F0") });
            case EFFECT_RAINBOW:        return(Pair { QColor("#FF6B6B"), QColor("#7C83FF") });
            case EFFECT_AURORA:         return(Pair { QColor("#4ADE9C"), QColor("#8B7BFF") });
            case EFFECT_FIRE:           return(Pair { QColor("#FFC24B"), QColor("#FF4D2E") });
            case EFFECT_OCEAN:          return(Pair { QColor("#5EEAD4"), QColor("#2F80ED") });
            case EFFECT_NEON:           return(Pair { QColor("#FF4FD8"), QColor("#35D6FF") });
            case EFFECT_SUNSET:         return(Pair { QColor("#FFC36A"), QColor("#FF4F81") });
            case EFFECT_GALAXY:         return(Pair { QColor("#C9B8FF"), QColor("#5B6CFF") });
            case EFFECT_DARK_MATTER:    return(Pair { QColor("#E0B3FF"), QColor("#7A3CFF") });
            case EFFECT_ARCTIC:         return(Pair { QColor("#E6F6FF"), QColor("#4CB8FF") });
            case EFFECT_FOREST:         return(Pair { QColor("#B6F07A"), QColor("#1FA85A") });
            case EFFECT_CANDY:          return(Pair { QColor("#FFB8E2"), QColor("#7FE8CF") });
            case EFFECT_OFF:            return(Pair { QColor("#9C9CA8"), QColor("#6E6E7A") });
            default:
            {
                /* Deep colours are lifted, so they still read on the dark tile */
                float  h, s, l;
                color.getHslF(&h, &s, &l);
                QColor base  = QColor::fromHslF(qMax(0.0f, h), s, qBound(0.52f, l, 0.92f));
                QColor light = QColor::fromHslF(qMax(0.0f, h), s, qMin(0.97f, qMax(0.52f, l) + 0.20f));
                return(Pair { light, base });
            }
        }
    }

    QPainterPath Star(QPointF c, double r)
    {
        QPainterPath star;
        star.moveTo(c.x(), c.y() - r);
        for(int i = 1; i <= 4; i++)
        {
            double a = -PI / 2 + i * PI / 2;
            star.quadTo(c + QPointF(std::cos(a - PI / 4), std::sin(a - PI / 4)) * r * 0.16, c + QPointF(std::cos(a), std::sin(a)) * r);
        }
        return(star);
    }

    /* An arch of light, its ends gone */
    template<typename Line> void Dome(const Line& line, double x, double half, const QBrush& brush, double width)
    {
        QPainterPath arc;
        const QRectF round(x - half, -0.52, half * 2.0, 1.60);
        arc.arcMoveTo(round, 168);
        arc.arcTo(round, 168, -156);
        line(arc, brush, width);
    }

    /* Points evenly along, joined by straight lines */
    QPainterPath Jagged(std::initializer_list<double> heights)
    {
        QPainterPath line;
        int          i = 0;
        for(double y : heights)
        {
            const QPointF at(-1.0 + 2.0 * i / (double)(heights.size() - 1), y);
            if(i++ == 0) line.moveTo(at); else line.lineTo(at);
        }
        return(line);
    }

    QPainterPath SineLine(double y, double height, double phase)
    {
        QPainterPath line;
        for(int i = 0; i <= 40; i++)
        {
            double  x = -1.0 + i / 20.0;
            QPointF at(x, y + std::sin(x * PI * 1.25 + phase) * height);
            if(i == 0) line.moveTo(at); else line.lineTo(at);
        }
        return(line);
    }
}

TrapShackEffectLogoItem::TrapShackEffectLogoItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(33);
    connect(&timer, &QTimer::timeout, this, [this]() { Repaint(); });
    connect(this, &TrapShackEffectLogoItem::Changed, this, [this]() { UpdateTimer(); Repaint(); });
    connect(this, &QQuickItem::visibleChanged,       this, [this]() { UpdateTimer(); });
}

void TrapShackEffectLogoItem::UpdateTimer()
{
    const bool moving = animate && isVisible() && TrapShackGlowPreview::IsAnimated(effect);

    if(moving && !timer.isActive())       timer.start();
    else if(!moving && timer.isActive())  timer.stop();
}

void TrapShackEffectLogoItem::paint(QPainter* painter)
{
    Draw(painter, QRectF(0, 0, width(), height()), effect, color, timer.isActive() ? TrapShackGlowPreview::Now() : 0.0, plain);
}

/*---------------------------------------------------------*\
| The symbol over its own light: the same picture blurred   |
\*---------------------------------------------------------*/
void TrapShackEffectLogoItem::Draw(QPainter* p, const QRectF& area, int effect, const QColor& color, double t, bool plain)
{
    const double side = qMin(area.width(), area.height());
    const double dpr  = p->device() != nullptr ? p->device()->devicePixelRatioF() : 1.0;
    const int    dots = qMax(1, qRound(side * dpr));

    QImage picture(dots, dots, QImage::Format_ARGB32_Premultiplied);
    picture.fill(Qt::transparent);
    QPainter symbol(&picture);
    symbol.setRenderHint(QPainter::Antialiasing);
    symbol.translate(dots / 2.0, dots / 2.0);
    symbol.scale(dots * 0.30, dots * 0.30);
    symbol.setPen(Qt::NoPen);
    Symbol(&symbol, effect, Colours(effect, color), t, plain);
    if(plain)
    {
        symbol.resetTransform();
        symbol.setCompositionMode(QPainter::CompositionMode_SourceIn);
        symbol.fillRect(picture.rect(), color);
    }
    symbol.end();

    const QRectF at(area.center().x() - side / 2, area.center().y() - side / 2, side, side);
    if(plain)
    {
        p->drawImage(at, picture);
        return;
    }
    const QImage small = picture.scaled(qMax(1, dots / 4), qMax(1, dots / 4), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                .scaled(qMax(1, dots / 9), qMax(1, dots / 9), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    p->save();
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->drawImage(at, small.scaled(dots, dots, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    p->drawImage(at, picture);
    p->restore();
}

/* In units of its radius, round the middle */
void TrapShackEffectLogoItem::Symbol(QPainter* p, int effect, const Pair& c, double t, bool plain)
{
    QLinearGradient ink(QPointF(-0.8, -1), QPointF(0.8, 1));
    ink.setColorAt(0.0, c.from);
    ink.setColorAt(1.0, c.to);

    auto line = [&](const QPainterPath& path, const QBrush& brush, double width = THIN)
    {
        p->strokePath(path, QPen(brush, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    auto disc = [&](QPointF at, double r, const QBrush& brush)
    {
        p->setBrush(brush);
        p->drawEllipse(at, r, r);
    };
    auto circle = [](QPointF at, double r) { QPainterPath path; path.addEllipse(at, r, r); return(path); };

    switch(effect)
    {
        case EFFECT_BREATHING:
        {
            const double swell = t > 0 ? 0.5 - 0.5 * std::cos(t * 1.8) : 1.0;
            Dome(line, 0.0, 1.0, Faded(c.from, 0.35 + 0.65 * swell), 0.13);
            break;
        }

        case EFFECT_FLASH:
        {
            /* Bars of light, tall in the middle, going on and off together */
            const bool   lit = t <= 0 || std::fmod(t, 1.1) < 0.7;
            const double half[] = { 0.06, 0.20, 0.44, 0.26, 0.62, 0.26, 0.44, 0.20, 0.06 };
            p->setOpacity(lit ? 1.0 : 0.30);
            for(int i = 0; i < 9; i++)
            {
                QPainterPath bar(QPointF(-0.96 + i * 0.24, -half[i]));
                bar.lineTo(-0.96 + i * 0.24, half[i]);
                line(bar, ink);
            }
            break;
        }

        case EFFECT_SPECTRUM:
        {
            /* Round and round through every colour */
            QLinearGradient turn(QPointF(-1, 0), QPointF(1, 0));
            for(int i = 0; i <= 6; i++)
            {
                const double at = 0.95 - i * 0.13 + t * 0.12;
                turn.setColorAt(i / 6.0, QColor::fromHslF((float)(at - std::floor(at)), 0.90f, 0.64f));
            }
            for(int half = 0; half < 2; half++)
            {
                p->save();
                p->rotate(half * 180.0);
                QPainterPath arc;
                arc.arcMoveTo(QRectF(-0.84, -0.84, 1.68, 1.68), 172);
                arc.arcTo(QRectF(-0.84, -0.84, 1.68, 1.68), 172, -132);
                line(arc, turn, 0.12);
                QPainterPath head(QPointF(0.72, -0.94));
                head.lineTo(0.68, -0.50);
                head.lineTo(0.24, -0.52);
                line(head, turn, 0.12);
                p->restore();
            }
            break;
        }

        case EFFECT_RAINBOW:
        {
            /* Every colour side by side along a waveform */
            QLinearGradient band(QPointF(-1, 0), QPointF(1, 0));
            for(int i = 0; i <= 6; i++)
            {
                const double at = 0.93 + i * 0.14 - t * 0.12;
                band.setColorAt(i / 6.0, QColor::fromHslF((float)(at - std::floor(at)), 0.90f, 0.64f));
            }
            line(Jagged({ 0.05, 0.05, -0.18, 0.20, -0.46, 0.40, -0.62, 0.52, -0.40, 0.26, -0.20, 0.05, 0.05 }), band, 0.10);
            break;
        }

        case EFFECT_COMET:
        {
            /* A long tail, narrowing away from a bright head */
            const double drift = t > 0 ? std::sin(t * 2.2) * 0.06 : 0.0;
            p->translate(drift, -drift * 0.7);
            QPainterPath tail(QPointF(0.86, -0.56));
            tail.cubicTo(0.30, -0.50, -0.42, -0.06, -0.90, 0.58);
            tail.cubicTo(-0.22, 0.24, 0.52, -0.10, 0.86, -0.56);
            QLinearGradient fade(QPointF(0.86, -0.56), QPointF(-0.90, 0.58));
            fade.setColorAt(0.0, c.from);
            fade.setColorAt(1.0, Faded(c.to, 0.10));
            line(tail, fade, 0.07);
            disc(QPointF(0.80, -0.50), 0.13, c.from);
            break;
        }

        case EFFECT_STARLIGHT:
        {
            auto twinkle = [t](double offset) { return(t > 0 ? 0.65 + 0.35 * std::sin(t * 2.6 + offset) : 1.0); };
            p->setOpacity(twinkle(0.0)); p->fillPath(Star(QPointF(-0.18, 0.12), 0.86), ink);
            p->setOpacity(twinkle(2.1)); p->fillPath(Star(QPointF(0.66, -0.62), 0.40), ink);
            p->setOpacity(twinkle(4.2)); p->fillPath(Star(QPointF(0.70, 0.72), 0.28), ink);
            break;
        }

        case EFFECT_HEARTBEAT:
        {
            /* A pulse, strongest on the beat */
            const double beat = t > 0 ? std::pow(qMax(0.0, std::sin(t * 4.2)), 6.0) : 1.0;
            p->scale(1.0, 0.82 + 0.18 * beat);
            line(Jagged({ 0.08, 0.08, 0.08, -0.12, 0.10, -0.78, 0.66, -0.34, 0.22, 0.00, 0.08, 0.08, 0.08 }), Faded(c.from, 0.55 + 0.45 * beat), 0.10);
            break;
        }

        case EFFECT_WAVE:
            line(SineLine(0.0, 0.46, t * 2.6), ink, 0.12);
            line(SineLine(0.0, 0.26, t * 2.6 + 1.1), Faded(c.to, 0.35), 0.06);
            break;

        case EFFECT_SCANNER:
        {
            const double at = t > 0 ? std::sin(t * 2.2) * 2.0 : 0.0;
            for(int i = -2; i <= 2; i++)
            {
                const double near = qMax(0.0, 1.0 - std::fabs(i - at) * 0.42);
                const double half = 0.30 + 0.62 * near;
                QPainterPath bar(QPointF(i * 0.42, -half));
                bar.lineTo(i * 0.42, half);
                line(bar, Faded(near > 0.8 ? c.from : c.to, 0.22 + 0.78 * near), 0.17);
            }
            break;
        }

        case EFFECT_AURORA:
            for(int i = 0; i < 3; i++)
            {
                const double x    = -0.72 + i * 0.56;
                const double sway = std::sin(t * 1.1 + i * 1.4) * 0.10;
                const double top  = -0.92 + std::fabs(i - 1) * 0.26;
                QLinearGradient curtain(QPointF(0, top), QPointF(0, 0.95));
                curtain.setColorAt(0.0, Faded(c.to, 0.10));
                curtain.setColorAt(0.5, c.to);
                curtain.setColorAt(1.0, c.from);
                QPainterPath fold(QPointF(x + 0.16, top));
                fold.cubicTo(x - 0.30 + sway, top + 0.60, x + 0.62 + sway, 0.30, x + 0.10, 0.92);
                line(fold, curtain, 0.25);
            }
            break;

        case EFFECT_FIRE:
        {
            const double lick = std::sin(t * 5.0) * 0.06;
            QPainterPath flame(QPointF(0.06 + lick, -1.05));
            flame.cubicTo(0.16, -0.52, 0.76, -0.30, 0.76, 0.30);
            flame.cubicTo(0.76, 0.78, 0.42, 1.02, 0.0, 1.02);
            flame.cubicTo(-0.44, 1.02, -0.76, 0.76, -0.76, 0.30);
            flame.cubicTo(-0.76, -0.02, -0.56, -0.26, -0.42, -0.42);
            flame.cubicTo(-0.36, -0.20, -0.26, -0.10, -0.12, -0.08);
            flame.cubicTo(-0.26, -0.48, -0.16, -0.86, 0.06 + lick, -1.05);
            QLinearGradient heat(QPointF(0, -1), QPointF(0, 1));
            heat.setColorAt(0.0, c.to);
            heat.setColorAt(1.0, QColor("#FF8A3D"));
            p->fillPath(flame, heat);
            QPainterPath core(QPointF(0.04, 0.06 - lick));
            core.cubicTo(0.10, 0.34, 0.38, 0.40, 0.38, 0.66);
            core.cubicTo(0.38, 0.90, 0.20, 1.02, 0.0, 1.02);
            core.cubicTo(-0.22, 1.02, -0.36, 0.88, -0.36, 0.66);
            core.cubicTo(-0.36, 0.42, -0.08, 0.34, 0.04, 0.06 - lick);
            p->fillPath(core, c.from);
            break;
        }

        case EFFECT_OCEAN:
        {
            /* The sea in a porthole */
            p->save();
            p->setClipPath(circle(QPointF(0, 0), 0.96));
            for(int i = 0; i < 3; i++)
            {
                QPainterPath sea = SineLine(-0.20 + i * 0.40, 0.11, t * (1.5 - i * 0.3) + i * 1.5);
                sea.lineTo(1, 1); sea.lineTo(-1, 1); sea.closeSubpath();
                const double k = i / 2.0;
                p->fillPath(sea, QColor::fromRgbF((float)(c.from.redF()   + (c.to.redF()   - c.from.redF())   * k),
                                                  (float)(c.from.greenF() + (c.to.greenF() - c.from.greenF()) * k),
                                                  (float)(c.from.blueF()  + (c.to.blueF()  - c.from.blueF())  * k), 0.85f));
            }
            p->restore();
            line(circle(QPointF(0, 0), 0.96), ink, 0.10);
            break;
        }

        case EFFECT_NEON:
        {
            /* Two bent tubes, glow and all */
            const double hum = t > 0 ? 0.85 + 0.15 * std::sin(t * 7.0) : 1.0;
            QPainterPath triangle(QPointF(0, -0.92));
            triangle.lineTo(0.94, 0.72); triangle.lineTo(-0.94, 0.72); triangle.closeSubpath();
            const QPainterPath ring = circle(QPointF(0, 0.14), 0.50);
            p->setOpacity(hum);
            if(!plain)
            {
                line(triangle, Faded(c.from, 0.22), 0.34);
                line(ring,     Faded(c.to, 0.22),   0.34);
            }
            line(triangle, c.from, 0.12);
            line(ring,     c.to,   0.12);
            break;
        }

        case EFFECT_SUNSET:
        {
            const double sink = t > 0 ? std::sin(t * 0.9) * 0.05 : 0.0;
            QLinearGradient sun(QPointF(0, -0.9), QPointF(0, 0.8));
            sun.setColorAt(0.0, c.from);
            sun.setColorAt(1.0, c.to);

            /* Cut a hundred times larger: path arithmetic flattens curves to steps of its own size */
            QPainterPath cut = circle(QPointF(0, sink * 100), 94);
            for(int i = 0; i < 4; i++)
            {
                QPainterPath slit;
                slit.addRect(QRectF(-110, 6 + i * 24, 220, 6 + i * 3));
                cut = cut.subtracted(slit);
            }
            p->fillPath(QTransform::fromScale(0.01, 0.01).map(cut), sun);
            break;
        }

        case EFFECT_GALAXY:
        {
            p->rotate(-24 + t * 14);
            p->scale(1.0, 0.82);
            for(int arm = 0; arm < 2; arm++)
            {
                QPainterPath spiral;
                for(int i = 0; i <= 44; i++)
                {
                    const double k = i / 44.0;
                    const double a = k * PI * 1.45 + arm * PI;
                    const double r = 0.16 + k * 0.90;
                    const QPointF at(std::cos(a) * r, std::sin(a) * r);
                    if(i == 0) spiral.moveTo(at); else spiral.lineTo(at);
                }
                QRadialGradient fade(QPointF(0, 0), 1.1);
                fade.setColorAt(0.0, c.from);
                fade.setColorAt(1.0, Faded(c.to, 0.45));
                line(spiral, fade, 0.15);
            }
            disc(QPointF(0, 0), 0.24, QColor("#F4EEFF"));
            disc(QPointF(0.50, -0.92), 0.07, Faded(c.from, 0.9));
            disc(QPointF(-0.58, 0.94), 0.06, Faded(c.from, 0.7));
            break;
        }

        case EFFECT_DARK_MATTER:
        {
            /* A black hole: the ring behind it, the hole, the ring in front */
            p->rotate(-20 + std::sin(t * 0.8) * 5.0);
            const QRectF disk(-1.06, -0.32, 2.12, 0.64);
            QPainterPath back, front;
            back.arcMoveTo(disk, 0);    back.arcTo(disk, 0, 180);
            front.arcMoveTo(disk, 180); front.arcTo(disk, 180, 180);
            line(back, Faded(c.to, 0.75));
            disc(QPointF(0, 0), 0.58, QColor(8, 6, 14));
            line(circle(QPointF(0, 0), 0.58), ink, 0.08);
            line(front, ink, 0.15);
            break;
        }

        case EFFECT_RIPPLE:
            /* Rings spreading out of the middle, fading as they grow */
            disc(QPointF(0, 0), 0.10, ink);
            for(int i = 0; i < 3; i++)
            {
                const double grow = std::fmod((t > 0 ? t * 0.55 : 0.10) + i / 3.0, 1.0);
                line(circle(QPointF(0, 0), 0.22 + 0.74 * grow), Faded(grow < 0.5 ? c.from : c.to, 1.0 - 0.85 * grow));
            }
            break;

        case EFFECT_GRADIENT:
        {
            /* An arch of light fading away below it */
            QLinearGradient fall(QPointF(0, -0.52), QPointF(0, 0.45));
            fall.setColorAt(0.0, Faded(c.from, 0.55));
            fall.setColorAt(1.0, Faded(c.to, 0.0));
            const QRectF round(-1.0, -0.52, 2.0, 1.60);
            QPainterPath under;
            under.arcMoveTo(round, 168);
            under.arcTo(round, 168, -156);
            under.closeSubpath();
            p->fillPath(under, fall);
            Dome(line, 0.0, 1.0, ink, 0.13);
            break;
        }

        case EFFECT_METEOR:
            /* Three streaks falling the same way, the middle one largest */
            for(int i = 0; i < 3; i++)
            {
                const double  slip = t > 0 ? std::sin(t * 2.4 + i * 2.1) * 0.10 : 0.0;
                const double  size = i == 1 ? 1.0 : 0.62;
                const QPointF head(0.66 - i * 0.42 - slip, -0.18 + i * 0.40 - (i == 1 ? 0.30 : 0.0) + slip * 0.7);
                const QPointF tail = head + QPointF(-1.10, 0.74) * size;
                QLinearGradient fade(head, tail);
                fade.setColorAt(0.0, c.from);
                fade.setColorAt(1.0, Faded(c.to, 0.0));
                QPainterPath streak(head);
                streak.lineTo(tail);
                line(streak, fade, 0.10 * size + 0.02);
                disc(head, 0.11 * size, c.from);
            }
            break;

        case EFFECT_CANDLE:
        {
            /* A candle, its wick, and a flame that sways */
            const double sway = t > 0 ? std::sin(t * 3.1) * 0.05 + std::sin(t * 7.3) * 0.02 : 0.0;
            QPainterPath body;
            body.addRoundedRect(QRectF(-0.46, 0.02, 0.92, 0.96), 0.14, 0.14);
            p->fillPath(body, Faded(c.to, 0.22));
            line(body, ink, 0.10);
            QPainterPath wick(QPointF(0, 0.02));
            wick.lineTo(0, -0.14);
            line(wick, Faded(c.to, 0.8), 0.07);
            QPainterPath flame(QPointF(sway, -1.02));
            flame.cubicTo(0.42 + sway, -0.56, 0.34, -0.14, 0.0, -0.14);
            flame.cubicTo(-0.34, -0.14, -0.42 + sway, -0.56, sway, -1.02);
            p->fillPath(flame, ink);
            break;
        }

        case EFFECT_CHASE:
        {
            /* Three lights, one lit at a time, stepping along */
            const int lit = t > 0 ? (int)std::floor(t * 3.0) % 3 : 0;
            for(int i = 0; i < 3; i++)
            {
                const QPointF at(-0.66 + i * 0.66, 0.0);
                if(i == lit) disc(at, 0.27, ink);
                else         line(circle(at, 0.20), Faded(c.to, 0.55), 0.10);
            }
            break;
        }

        case EFFECT_RAIN:
        {
            /* Three drops falling at slightly different speeds */
            for(int i = 0; i < 3; i++)
            {
                const double fall = t > 0 ? std::fmod(t * (0.55 + i * 0.12) + i * 0.37, 1.0) : 0.25 + i * 0.25;
                const double x    = -0.60 + i * 0.60;
                const double y    = -0.70 + fall * 1.2 + (i == 1 ? -0.15 : 0.15);
                QPainterPath drop(QPointF(x, y - 0.44));
                drop.cubicTo(x + 0.25, y - 0.10, x + 0.26, y + 0.20, x, y + 0.24);
                drop.cubicTo(x - 0.26, y + 0.20, x - 0.25, y - 0.10, x, y - 0.44);
                p->setOpacity(1.0 - 0.45 * fall);
                p->fillPath(drop, i == 1 ? QBrush(c.from) : ink);
            }
            p->setOpacity(1.0);
            break;
        }

        case EFFECT_ARCTIC:
        {
            /* A snowflake, turning slowly */
            p->rotate(t > 0 ? t * 8.0 : 0.0);
            QPainterPath flake;
            for(int i = 0; i < 6; i++)
            {
                const double a = i * PI / 3.0;
                const QPointF dir(std::cos(a), std::sin(a));
                const QPointF side(-dir.y(), dir.x());
                flake.moveTo(0, 0);
                flake.lineTo(dir * 0.92);
                flake.moveTo(dir * 0.55 + side * 0.20);
                flake.lineTo(dir * 0.72);
                flake.lineTo(dir * 0.55 - side * 0.20);
            }
            line(flake, ink, 0.10);
            break;
        }

        case EFFECT_FOREST:
        {
            /* A pine tree, three tiers, swaying a touch at the top */
            const double sway = t > 0 ? std::sin(t * 1.4) * 0.04 : 0.0;
            QLinearGradient leaf(QPointF(0, -1), QPointF(0, 0.7));
            leaf.setColorAt(0.0, c.from);
            leaf.setColorAt(1.0, c.to);
            for(int i = 0; i < 3; i++)
            {
                const double top  = -0.98 + i * 0.44;
                const double half = 0.38 + i * 0.18;
                const double lean = sway * (2 - i);
                QPainterPath tier(QPointF(lean, top));
                tier.lineTo(half, top + 0.62);
                tier.lineTo(-half, top + 0.62);
                tier.closeSubpath();
                p->fillPath(tier, leaf);
            }
            QPainterPath trunk(QPointF(0, 0.70));
            trunk.lineTo(0, 0.96);
            line(trunk, Faded(c.to, 0.8), 0.16);
            break;
        }

        case EFFECT_CANDY:
        {
            /* A wrapped sweet, rocking gently */
            p->rotate(-18 + (t > 0 ? std::sin(t * 1.6) * 6.0 : 0.0));
            QPainterPath wings;
            wings.moveTo(-0.42, 0); wings.lineTo(-0.98, -0.36); wings.lineTo(-0.98, 0.36); wings.closeSubpath();
            wings.moveTo(0.42, 0);  wings.lineTo(0.98, -0.36);  wings.lineTo(0.98, 0.36);  wings.closeSubpath();
            p->fillPath(wings, Faded(c.to, 0.85));
            QLinearGradient sweet(QPointF(-0.5, -0.5), QPointF(0.5, 0.5));
            sweet.setColorAt(0.0, c.from);
            sweet.setColorAt(1.0, c.to);
            disc(QPointF(0, 0), 0.50, sweet);
            QPainterPath stripe;
            stripe.moveTo(-0.22, -0.40); stripe.cubicTo(0.10, -0.15, -0.10, 0.15, 0.22, 0.40);
            line(stripe, QColor(255, 255, 255, 150), 0.10);
            break;
        }

        case EFFECT_OFF:
        {
            QPainterPath arc;
            arc.arcMoveTo(QRectF(-0.85, -0.75, 1.7, 1.7), 55);
            arc.arcTo(QRectF(-0.85, -0.75, 1.7, 1.7), 55, -290);
            arc.moveTo(0, -0.95);
            arc.lineTo(0, -0.05);
            line(arc, ink);
            break;
        }

        default:
        {
            /* Static, and any effect added later: one steady sweep of light */
            QPainterPath sweep;
            sweep.arcMoveTo(QRectF(-0.86, -0.62, 1.72, 1.24), 152);
            sweep.arcTo(QRectF(-0.86, -0.62, 1.72, 1.24), 152, -196);
            QLinearGradient along(QPointF(-0.9, 0), QPointF(0.9, 0));
            along.setColorAt(0.0, Faded(c.to, 0.15));
            along.setColorAt(0.6, c.to);
            along.setColorAt(1.0, c.from);
            line(sweep, along, 0.15);
            QPainterPath under(QPointF(-0.88, 0.34));
            under.quadTo(-0.20, 0.10, 0.34, 0.16);
            line(under, along, 0.07);
            break;
        }
    }
}
