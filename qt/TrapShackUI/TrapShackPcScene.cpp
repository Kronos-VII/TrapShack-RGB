/*---------------------------------------------------------*\
| TrapShackPcScene.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPcScene.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackSync.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QQuickWindow>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cmath>

using namespace TrapShackPcCompose;

namespace
{
    float Linear(int byte)
    {
        static const std::vector<float> table = []()
        {
            std::vector<float> t(256);
            for(int i = 0; i < 256; i++)
            {
                double s = i / 255.0;
                t[(size_t)i] = (float)(s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4));
            }
            return(t);
        }();
        return(table[(size_t)std::clamp(byte, 0, 255)]);
    }

    /*-----------------------------------------------------*\
    | The render's pictures, read into layers at their own  |
    | size. Read again whenever the PC changes size, so     |
    | nothing large stays in memory                         |
    \*-----------------------------------------------------*/
    Layers Load(QPointF& pump, double& pump_radius)
    {
        Layers layers;
        QImage base(QStringLiteral(":/images/pc/base.png"));
        QImage seen(QStringLiteral(":/images/pc/emit.png"));
        if(base.isNull() || seen.isNull()) return(layers);
        base = base.convertToFormat(QImage::Format_Grayscale8);
        seen = seen.convertToFormat(QImage::Format_RGB888);

        layers.width  = base.width();
        layers.height = base.height();
        const size_t count = (size_t)layers.width * (size_t)layers.height;

        layers.base.resize(count);
        for(int y = 0; y < layers.height; y++)
        {
            const uchar* row = base.constScanLine(y);
            for(int x = 0; x < layers.width; x++) layers.base[(size_t)y * layers.width + x] = Linear(row[x]);
        }

        for(int z = 0; z < ZONES; z++)
        {
            QImage g(QStringLiteral(":/images/pc/glow_%1.png").arg(z));
            const float scale = g.text(QStringLiteral("scale")).toFloat();
            g = g.convertToFormat(QImage::Format_Grayscale8).scaled(layers.width, layers.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            layers.glow[z].resize(count);
            for(int y = 0; y < layers.height; y++)
            {
                const uchar* row = g.constScanLine(y);
                for(int x = 0; x < layers.width; x++)
                {
                    const float v = row[x] / 255.0f;
                    layers.glow[z][(size_t)y * layers.width + x] = v * v * scale;
                }
            }
        }

        layers.direct[0].resize(count);
        layers.direct[1].resize(count);
        for(int y = 0; y < layers.height; y++)
        {
            const uchar* row = seen.constScanLine(y);
            for(int x = 0; x < layers.width; x++)
            {
                const uchar* p = row + x * 3;
                layers.direct[0][(size_t)y * layers.width + x] = Direct{ p[0], (uint8_t)(p[1] * PLACES / 256), p[2] / 255.0f };
            }
        }

        const QStringList at = seen.text(QStringLiteral("pump")).split(' ');
        if(at.size() == 3) { pump = QPointF(at[0].toDouble(), at[1].toDouble()); pump_radius = at[2].toDouble(); }
        return(layers);
    }
}

TrapShackPcSceneItem::TrapShackPcSceneItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    timer.setInterval(33);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    connect(this, &TrapShackPcSceneItem::Changed, this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged,    this, [this]() { UpdateTimer(); });
    UpdateTimer();
}

void TrapShackPcSceneItem::UpdateTimer()
{
    const bool moving = animate && isVisible() && brightness > 0 && TrapShackGlowPreview::IsAnimated(effect);
    if(moving && !timer.isActive())      timer.start();
    else if(!moving && timer.isActive()) timer.stop();
}

void TrapShackPcSceneItem::Prepare(int width, int height)
{
    if(layers.width == width && layers.height == height) return;
    QPointF at;
    double  radius = 0.0;
    Layers  full = Load(at, radius);
    if(full.width == 0) { layers = Layers(); return; }
    render_scale = (double)width / full.width;
    pump         = at * render_scale;
    pump_radius  = radius * render_scale;
    layers       = Scale(full, width, height);
    frame        = QImage(width, height, QImage::Format_RGB32);
}

void TrapShackPcSceneItem::paint(QPainter* painter)
{
    /*-----------------------------------------------------*\
    | The render keeps its shape and sits in the middle;    |
    | its edges are the page's own black                    |
    \*-----------------------------------------------------*/
    const double dpr    = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const double aspect = 4.0 / 3.0;
    double w = width(), h = width() / aspect;
    if(h > height()) { h = height(); w = h * aspect; }
    if(w < 20) return;
    const QRectF area((width() - w) / 2.0, (height() - h) / 2.0, w, h);

    Prepare((int)std::lround(w * dpr), (int)std::lround(h * dpr));
    if(layers.width == 0) return;

    /*-----------------------------------------------------*\
    | Each light's colour now, and each zone's average      |
    \*-----------------------------------------------------*/
    static Rgb lights[DEVICES][PLACES];
    Rgb        zones[ZONES];
    int        counted[ZONES] = {};
    for(int d = 0; d < DEVICES; d++) std::fill(lights[d], lights[d] + PLACES, Rgb());

    const bool lit = brightness > 0 && effect != EFFECT_OFF;
    if(lit)
    {
        TrapShackLightingState state;
        state.effect     = effect;
        state.color      = ToRGBColor((unsigned int)color.red(), (unsigned int)color.green(), (unsigned int)color.blue());
        state.brightness = std::max(1, brightness);
        state.speed      = speed;
        const double t   = timer.isActive() ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);

        /* The devices the render's lights use */
        const std::array<int, 18> used = { 2, 4, 5, 6, 7, 8, 10, 11, 12, 20, 21, 22, 30, 31, 32, 40, 50, 51 };
        for(int dev : used)
        {
            const int z = ZoneOf(dev);
            for(int p = 0; p < PLACES; p++)
            {
                RGBColor c = TrapShackSync::LedColor(state, t, (unsigned int)dev, (unsigned int)(dev * 64 + p), (float)p / PLACES);
                Rgb& l = lights[dev][p];
                l = Rgb{ Linear((int)RGBGetRValue(c)), Linear((int)RGBGetGValue(c)), Linear((int)RGBGetBValue(c)) };
                zones[z].r += l.r; zones[z].g += l.g; zones[z].b += l.b;
            }
            counted[z] += PLACES;
        }
        for(int z = 0; z < ZONES; z++)
        {
            if(counted[z] == 0) continue;
            zones[z].r /= counted[z]; zones[z].g /= counted[z]; zones[z].b /= counted[z];
        }
    }

    Compose(layers, zones, lights, reinterpret_cast<uint32_t*>(frame.bits()));
    frame.setDevicePixelRatio(dpr);
    painter->drawImage(area.topLeft(), frame);

    /*-----------------------------------------------------*\
    | Soften the picture's edges into the page, so the      |
    | glow and the desk's reflection never end in a line    |
    \*-----------------------------------------------------*/
    QColor clear = ground; clear.setAlpha(0);
    auto fade = [&](const QRectF& band, QPointF from, QPointF to)
    {
        QLinearGradient g(from, to);
        g.setColorAt(0.0, clear);
        g.setColorAt(1.0, ground);
        painter->fillRect(band, g);
    };
    const double side = area.width() * 0.06, foot = area.height() * 0.14;
    fade(QRectF(area.left(), area.top(), side, area.height()), QPointF(area.left() + side, 0), QPointF(area.left(), 0));
    fade(QRectF(area.right() - side, area.top(), side, area.height()), QPointF(area.right() - side, 0), QPointF(area.right(), 0));
    fade(QRectF(area.left(), area.bottom() - foot, area.width(), foot), QPointF(0, area.bottom() - foot), QPointF(0, area.bottom()));

    /*-----------------------------------------------------*\
    | Your CPU temperature on the pump's screen             |
    \*-----------------------------------------------------*/
    if(cpu_temp > 0 && pump_radius > 0)
    {
        const QPointF c = area.topLeft() + pump / dpr;
        const double  r = pump_radius / dpr;
        QFont f(QStringLiteral("Cascadia Code"));
        f.setPixelSize(std::max(6, (int)(r * 0.62)));
        f.setWeight(QFont::Light);
        painter->setFont(f);
        painter->setPen(QColor(232, 232, 236, 230));
        painter->drawText(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), Qt::AlignCenter, QString::number(cpu_temp) + QChar(0x00B0));
    }
}
