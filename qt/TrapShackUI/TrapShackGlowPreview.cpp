/*---------------------------------------------------------*\
| TrapShackGlowPreview.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackSync.h"
#include "TrapShackTheme.h"

#include <QElapsedTimer>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>

namespace
{
    constexpr int SAMPLES = 40;

    /*-----------------------------------------------------*\
    | Effects that look the same on every LED: the swatch   |
    | shows them over time instead (left = now), so a       |
    | breathe or a heartbeat reads at a glance              |
    \*-----------------------------------------------------*/
    bool ShowsOverTime(int effect_id)
    {
        switch(effect_id)
        {
            case EFFECT_BREATHING:
            case EFFECT_FLASH:
            case EFFECT_SPECTRUM:
            case EFFECT_HEARTBEAT:
                return(true);
            default:
                return(false);
        }
    }
}

TrapShackGlowPreview::TrapShackGlowPreview(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    frame_timer.setInterval(33);     /* 30 fps while visible and moving */
    connect(&frame_timer, &QTimer::timeout, this, [this]()
    {
        if(!window()->isMinimized())
        {
            update();
        }
    });
}

QSize TrapShackGlowPreview::sizeHint() const
{
    return(QSize(64, 64));
}

double TrapShackGlowPreview::Now()
{
    static QElapsedTimer clock;

    if(!clock.isValid())
    {
        clock.start();
    }

    return(clock.elapsed() / 1000.0);
}

bool TrapShackGlowPreview::IsAnimated(int id)
{
    return(TrapShackSync::IsAnimated(id));
}

double TrapShackGlowPreview::PosterTime(int id)
{
    switch(id)
    {
        case EFFECT_COMET:      return(1.15);
        case EFFECT_SCANNER:    return(0.55);
        case EFFECT_STARLIGHT:  return(2.40);
        case EFFECT_GALAXY:     return(3.10);
        case EFFECT_DARK_MATTER: return(2.60);
        default:                return(1.00);
    }
}

void TrapShackGlowPreview::SetState(int new_effect, const QColor& new_color, int new_brightness, int new_speed)
{
    if((new_effect == effect_id) && (new_color == color) && (new_brightness == brightness) && (new_speed == speed))
    {
        return;
    }

    effect_id   = new_effect;
    color       = new_color;
    brightness  = new_brightness;
    speed       = new_speed;

    UpdateTimer();
    update();
}

void TrapShackGlowPreview::SetCornerRadius(qreal new_radius)
{
    radius = new_radius;
    update();
}

void TrapShackGlowPreview::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    UpdateTimer();
}

void TrapShackGlowPreview::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    frame_timer.stop();
}

void TrapShackGlowPreview::UpdateTimer()
{
    if(isVisible() && IsAnimated(effect_id))
    {
        if(!frame_timer.isActive())
        {
            frame_timer.start();
        }
    }
    else
    {
        frame_timer.stop();
    }
}

QColor TrapShackGlowPreview::LedColor(int id, const QColor& base, int bright, int spd, double position, double t, unsigned int index, const QColor& second, bool reverse)
{
    TrapShackLightingState state;
    QColor                 rgb = base.toRgb();

    state.effect     = id;
    state.color      = ToRGBColor((unsigned int)rgb.red(), (unsigned int)rgb.green(), (unsigned int)rgb.blue());
    state.brightness = bright;
    state.speed      = spd;
    state.reverse    = reverse;
    state.two_colors = second.isValid() && second.alpha() > 0;
    state.second     = ToRGBColor((unsigned int)second.red(), (unsigned int)second.green(), (unsigned int)second.blue());

    if(id == EFFECT_OFF)
    {
        return(QColor(0, 0, 0));
    }

    RGBColor c = TrapShackSync::LedColor(state, t, 0, index, (float)position);

    return(QColor(RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c)));
}

void TrapShackGlowPreview::Paint(QPainter& painter, const QRectF& area, qreal corner, int id, const QColor& base, int bright, int spd, double t, const QColor& second)
{
    QPainterPath shape;
    shape.addRoundedRect(area, corner, corner);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setClipPath(shape);
    painter.setPen(Qt::NoPen);

    painter.fillRect(area, QColor(0x0E, 0x0E, 0x12));

    if(id == EFFECT_OFF)
    {
        /*-------------------------------------------------*\
        | Power symbol                                      |
        \*-------------------------------------------------*/
        QPointF centre  = area.center();
        qreal   r       = qMin(area.width(), area.height()) * 0.18;
        QPen    pen(TrapShackTheme::TextMuted(), 2.2, Qt::SolidLine, Qt::RoundCap);

        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawArc(QRectF(centre.x() - r, centre.y() - r, r * 2.0, r * 2.0), 125 * 16, 290 * 16);
        painter.drawLine(QPointF(centre.x(), centre.y() - r - 2.0), QPointF(centre.x(), centre.y() - 1.0));
    }
    else
    {
        /*-------------------------------------------------*\
        | Keep previews readable at low brightness          |
        \*-------------------------------------------------*/
        int             shown   = 35 + (qBound(0, bright, 100) * 65) / 100;
        bool            timed   = ShowsOverTime(id);
        QLinearGradient strip(area.topLeft(), area.topRight());

        for(int i = 0; i < SAMPLES; i++)
        {
            double x = i / double(SAMPLES - 1);
            QColor c = timed ? LedColor(id, base, shown, spd, 0.0, t + x * 5.0, 0, second)
                             : LedColor(id, base, shown, spd, x * 0.999, t, (unsigned int)i, second);
            strip.setColorAt(x, c);
        }

        painter.fillRect(area, strip);

        /*-------------------------------------------------*\
        | Depth: a soft sheen on top and shade below, so    |
        | the swatch reads as light rather than paint       |
        \*-------------------------------------------------*/
        QLinearGradient sheen(area.topLeft(), area.bottomLeft());
        sheen.setColorAt(0.00, QColor(255, 255, 255, 34));
        sheen.setColorAt(0.42, QColor(255, 255, 255, 0));
        sheen.setColorAt(0.70, QColor(0, 0, 0, 0));
        sheen.setColorAt(1.00, QColor(0, 0, 0, 70));
        painter.fillRect(area, sheen);
    }

    painter.restore();

    /*-----------------------------------------------------*\
    | Hairline edge                                         |
    \*-----------------------------------------------------*/
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 26), 1.0));
    painter.drawRoundedRect(area.adjusted(0.5, 0.5, -0.5, -0.5), corner, corner);
    painter.restore();
}

void TrapShackGlowPreview::paintEvent(QPaintEvent*)
{
    QPainter painter(this);

    double t = IsAnimated(effect_id) ? Now() : PosterTime(effect_id);

    Paint(painter, QRectF(rect()), radius, effect_id, color, brightness, speed, t);
}
