/*---------------------------------------------------------*\
| TrapShackGlowPreview.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackTheme.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPen>
#include <QPainterPath>
#include <QRadialGradient>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>

namespace
{
    constexpr int       LED_COUNT   = 36;
    constexpr double    PI          = 3.14159265358979323846;

    double Clamp01(double v)
    {
        return((v < 0.0) ? 0.0 : ((v > 1.0) ? 1.0 : v));
    }

    QColor Scale(const QColor& c, double k)
    {
        k = Clamp01(k);
        return(QColor((int)(c.red() * k + 0.5), (int)(c.green() * k + 0.5), (int)(c.blue() * k + 0.5)));
    }

    /*-----------------------------------------------------*\
    | Stable per-LED pseudo-random value in [0,1)           |
    \*-----------------------------------------------------*/
    double Hash(double position)
    {
        double x = std::sin(position * 127.1 + 311.7) * 43758.5453;
        return(x - std::floor(x));
    }
}

TrapShackGlowPreview::TrapShackGlowPreview(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    frame_timer.setInterval(33);
    connect(&frame_timer, &QTimer::timeout, this, [this]()
    {
        /*-------------------------------------------------*\
        | Nothing to draw while the window is minimised     |
        \*-------------------------------------------------*/
        if(!window()->isMinimized())
        {
            update();
        }
    });

    clock.start();
}

QSize TrapShackGlowPreview::sizeHint() const
{
    return(QSize(720, 150));
}

QSize TrapShackGlowPreview::minimumSizeHint() const
{
    return(QSize(320, 150));
}

bool TrapShackGlowPreview::IsAnimated(int id)
{
    return((id != EFFECT_STATIC) && (id != EFFECT_OFF));
}

void TrapShackGlowPreview::SetState(int new_effect, const QColor& new_color, int new_brightness, int new_speed)
{
    effect_id   = new_effect;
    color       = new_color;
    brightness  = new_brightness;
    speed       = new_speed;

    UpdateTimer();
    update();
}

void TrapShackGlowPreview::SetTexts(const QString& new_title, const QString& new_subtitle, const QString& new_badge)
{
    title       = new_title;
    subtitle    = new_subtitle;
    badge       = new_badge;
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

QColor TrapShackGlowPreview::LedColor(int id, const QColor& base, int bright, int spd, double p, double t)
{
    double level = Clamp01(bright / 100.0);
    double rate  = 0.25 + Clamp01(spd / 100.0) * 1.75;     /* 0.25x .. 2x */

    switch(id)
    {
        case EFFECT_STATIC:
            return(Scale(base, level));

        case EFFECT_BREATHING:
        {
            double phase = 0.5 - 0.5 * std::cos(2.0 * PI * t * rate / 3.0);
            return(Scale(base, level * (0.08 + 0.92 * phase)));
        }

        case EFFECT_FLASH:
        {
            double phase = std::fmod(t * rate * 1.2, 1.0);
            return(Scale(base, (phase < 0.45) ? level : 0.0));
        }

        case EFFECT_SPECTRUM:
        {
            double hue = std::fmod(t * rate * 0.08, 1.0);
            return(Scale(QColor::fromHsvF(hue, 1.0, 1.0), level));
        }

        case EFFECT_RAINBOW:
        {
            double hue = std::fmod(p - t * rate * 0.12 + 10.0, 1.0);
            return(Scale(QColor::fromHsvF(hue, 1.0, 1.0), level));
        }

        case EFFECT_COMET:
        {
            double head = std::fmod(t * rate * 0.35, 1.4) - 0.2;
            double d    = head - p;
            double k    = (d >= 0.0) ? std::pow(Clamp01(1.0 - d / 0.30), 2.2) : (d > -0.02 ? 1.0 : 0.0);
            return(Scale(base, level * (0.04 + 0.96 * k)));
        }

        case EFFECT_STARLIGHT:
        {
            double s = std::sin(2.0 * PI * (t * rate * 0.45 + Hash(p)));
            double k = std::pow(Clamp01(s), 10.0);
            return(Scale(base, level * (0.06 + 0.94 * k)));
        }

        case EFFECT_OFF:
        default:
            return(QColor(0, 0, 0));
    }
}

void TrapShackGlowPreview::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF    area    = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const double    t       = clock.elapsed() / 1000.0;
    const double    radius  = 18.0;

    QPainterPath shape;
    shape.addRoundedRect(area, radius, radius);
    painter.setClipPath(shape);

    /*-----------------------------------------------------*\
    | Base                                                  |
    \*-----------------------------------------------------*/
    QLinearGradient base(area.topLeft(), area.bottomLeft());
    base.setColorAt(0.0, QColor(0x16, 0x16, 0x1B));
    base.setColorAt(1.0, QColor(0x0C, 0x0C, 0x0F));
    painter.fillRect(area, base);

    /*-----------------------------------------------------*\
    | LEDs along the bottom, with an ambient glow above     |
    \*-----------------------------------------------------*/
    const double    margin  = 28.0;
    const double    led_y   = area.bottom() - 30.0;
    const double    span    = area.width() - margin * 2.0;
    const double    step    = span / (LED_COUNT - 1);
    const double    dot     = (std::min)(10.0, step * 0.42);

    int sum_r = 0, sum_g = 0, sum_b = 0;

    QColor leds[LED_COUNT];
    for(int i = 0; i < LED_COUNT; i++)
    {
        leds[i] = LedColor(effect_id, color, brightness, speed, i / double(LED_COUNT - 1), t);
        sum_r += leds[i].red();
        sum_g += leds[i].green();
        sum_b += leds[i].blue();
    }

    QColor average(sum_r / LED_COUNT, sum_g / LED_COUNT, sum_b / LED_COUNT);

    /*-----------------------------------------------------*\
    | Ambient wash, the way lit fans light up a case        |
    \*-----------------------------------------------------*/
    {
        QRadialGradient wash(QPointF(area.center().x(), led_y + 30.0), area.width() * 0.62);
        QColor inner = average; inner.setAlpha(110);
        QColor mid   = average; mid.setAlpha(28);
        wash.setColorAt(0.0, inner);
        wash.setColorAt(0.45, mid);
        wash.setColorAt(1.0, QColor(0, 0, 0, 0));
        painter.fillRect(area, wash);
    }

    painter.setPen(Qt::NoPen);

    for(int i = 0; i < LED_COUNT; i++)
    {
        QPointF centre(area.left() + margin + step * i, led_y);
        QColor  c = leds[i];

        /*-------------------------------------------------*\
        | Halo                                              |
        \*-------------------------------------------------*/
        QRadialGradient halo(centre, dot * 2.6);
        QColor h0 = c; h0.setAlpha(150);
        QColor h1 = c; h1.setAlpha(0);
        halo.setColorAt(0.0, h0);
        halo.setColorAt(1.0, h1);
        painter.setBrush(halo);
        painter.drawEllipse(centre, dot * 2.6, dot * 2.6);

        /*-------------------------------------------------*\
        | LED body: white-hot core for bright LEDs          |
        \*-------------------------------------------------*/
        double lum = (c.red() * 0.2126 + c.green() * 0.7152 + c.blue() * 0.0722) / 255.0;
        QRadialGradient body(centre, dot * 0.5);
        QColor core = c.lighter(100 + (int)(lum * 60.0));
        body.setColorAt(0.0, (lum > 0.05) ? core : QColor(0x20, 0x20, 0x26));
        body.setColorAt(1.0, (lum > 0.05) ? c : QColor(0x1A, 0x1A, 0x1F));
        painter.setBrush(body);
        painter.drawEllipse(centre, dot * 0.5, dot * 0.5);
    }

    /*-----------------------------------------------------*\
    | Text                                                  |
    \*-----------------------------------------------------*/
    painter.setClipping(false);

    QFont title_font = TrapShackTheme::UiFont(17.0, 700);
    QFont sub_font   = TrapShackTheme::UiFont(10.0, 400);
    QFont badge_font = TrapShackTheme::UiFont(8.5, 700);

    painter.setPen(TrapShackTheme::TextPrimary());
    painter.setFont(title_font);
    painter.drawText(QRectF(area.left() + 26.0, area.top() + 18.0, area.width() - 52.0, 32.0), Qt::AlignLeft | Qt::AlignVCenter, title);

    painter.setPen(TrapShackTheme::TextSecondary());
    painter.setFont(sub_font);
    painter.drawText(QRectF(area.left() + 26.0, area.top() + 50.0, area.width() - 52.0, 22.0), Qt::AlignLeft | Qt::AlignVCenter, subtitle);

    if(!badge.isEmpty())
    {
        QFontMetricsF   fm(badge_font);
        double          w   = fm.horizontalAdvance(badge) + 22.0;
        QRectF          pill(area.right() - 24.0 - w, area.top() + 22.0, w, 24.0);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 18));
        painter.drawRoundedRect(pill, 12.0, 12.0);

        painter.setBrush(TrapShackTheme::Success());
        painter.drawEllipse(QPointF(pill.left() + 11.0, pill.center().y()), 3.0, 3.0);

        painter.setPen(TrapShackTheme::TextSecondary());
        painter.setFont(badge_font);
        painter.drawText(pill.adjusted(18.0, 0.0, -4.0, 0.0), Qt::AlignLeft | Qt::AlignVCenter, badge);
    }

    /*-----------------------------------------------------*\
    | Hairline border                                       |
    \*-----------------------------------------------------*/
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 22), 1.0));
    painter.drawRoundedRect(area, radius, radius);
}
