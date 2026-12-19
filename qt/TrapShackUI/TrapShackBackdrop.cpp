/*---------------------------------------------------------*\
| TrapShackBackdrop.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackBackdrop.h"

#include <QCoreApplication>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPointer>
#include <QRadialGradient>
#include <QThreadPool>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace
{
    const qreal FOOT = 88.0;            /* the line over the service, above the foot of the window */

    QColor Faded(QColor color, qreal alpha)
    {
        color.setAlphaF((float)alpha);
        return(color);
    }

    void Glow(QPainter& painter, const QRectF& area, const QPointF& at, qreal reach, const QColor& color, qreal strength)
    {
        QRadialGradient light(at, reach);
        light.setColorAt(0.00, Faded(color, strength));
        light.setColorAt(0.30, Faded(color, strength * 0.45));
        light.setColorAt(0.65, Faded(color, strength * 0.11));
        light.setColorAt(1.00, Faded(color, 0.0));
        painter.fillRect(area, light);
    }

    float Corner(int x, int y, uint32_t seed)
    {
        uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return((float)((h ^ (h >> 16)) & 0xFFFF) / 65535.0f);
    }

    float Noise(float x, float y, uint32_t seed)
    {
        const int   cx = (int)std::floor(x), cy = (int)std::floor(y);
        const float fx = x - cx, fy = y - cy;
        const float u  = fx * fx * (3.0f - 2.0f * fx), v = fy * fy * (3.0f - 2.0f * fy);
        const float top = Corner(cx, cy, seed) * (1.0f - u) + Corner(cx + 1, cy, seed) * u;
        const float low = Corner(cx, cy + 1, seed) * (1.0f - u) + Corner(cx + 1, cy + 1, seed) * u;
        return(top * (1.0f - v) + low * v);
    }

    float Cloud(float x, float y, uint32_t seed)
    {
        float sum = 0.0f, part = 0.5f;
        for(uint32_t i = 0; i < 5; i++)
        {
            sum  += part * Noise(x, y, seed + i);
            x    *= 2.03f;
            y    *= 2.03f;
            part *= 0.5f;
        }
        return(sum);
    }
}

/* For every point of the picture, what the smoke adds: cool grey, thicker
   toward the top, and a little of the accent at the edges */
struct TrapShackBackdropItem::Haze
{
    QSize               size;
    std::vector<float>  grey, tint;
};

using Scene = TrapShackBackdropItem::Scene;

namespace
{
    /* Smoke: clouds pulled out of shape by other clouds, so it curls */
    std::shared_ptr<const TrapShackBackdropItem::Haze> Smoke(int w, int h)
    {
        auto haze  = std::make_shared<TrapShackBackdropItem::Haze>();
        haze->size = QSize(w, h);
        haze->grey.resize((size_t)w * h);
        haze->tint.resize((size_t)w * h);
        for(int y = 0; y < h; y++)
        {
            const float down = (float)y / h;
            for(int x = 0; x < w; x++)
            {
                const float px = x / 150.0f, py = y / 105.0f;
                const float bx = Cloud(px, py, 11u) - 0.5f, by = Cloud(px, py, 47u) - 0.5f;
                const float k  = std::clamp((Cloud(px + bx * 2.6f, py + by * 2.6f, 83u) - 0.34f) / 0.34f, 0.0f, 1.0f);
                const float edges = std::pow(std::abs((float)x / w - 0.5f) * 2.0f, 3.0f) * 0.5f + std::pow(down, 4.0f) * 0.5f;
                haze->grey[(size_t)y * w + x] = k * k * (15.0f - 6.0f * down);
                haze->tint[(size_t)y * w + x] = k * k * edges * 0.075f;
            }
        }
        return(haze);
    }

    /* Where the streak of light leaves the line over the service, and where it meets the edge */
    QPointF Bend(const Scene& scene) { return(QPointF(scene.side_width * 0.70, scene.size.height() - FOOT)); }
    QPointF Far(const Scene& scene)  { return(QPointF(scene.side_width, scene.size.height() - FOOT - scene.side_width * 0.30 * 0.78)); }

    /* The soft part of it, at half size. Takes a while, so never on the interface's thread once there is one to show */
    QImage Draw(const Scene& scene)
    {
        const TrapShackBackdropItem::Haze& haze = *scene.haze;
        const int                          w = haze.size.width(), h = haze.size.height();

        QImage   picture(w, h, QImage::Format_RGB32);
        QPainter p(&picture);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.scale(0.5, 0.5);

        const qreal   W = scene.size.width(), H = scene.size.height(), S = scene.side_width;
        const QColor& accent = scene.accent;

        const QRectF page(S, 0, W - S, H), bar(0, 0, S, H);

        /* The page: black, a little lifted behind the header */
        p.fillRect(page, scene.ground);
        QLinearGradient lift(QPointF(0, 0), QPointF(0, H));
        lift.setColorAt(0.00, QColor(255, 255, 255, 12));
        lift.setColorAt(0.14, QColor(255, 255, 255, 3));
        lift.setColorAt(1.00, QColor(255, 255, 255, 0));
        p.fillRect(page, lift);
        Glow(p, page, QPointF(S, H + 20), 260, accent, 0.10);
        Glow(p, page, QPointF(W + 30, H * 0.45), 190, scene.accent2, 0.07);

        /* The side bar: a step up, then red light rising from its foot */
        p.fillRect(bar, scene.side);
        p.setClipRect(bar);
        const QPointF bend = Bend(scene), far = Far(scene);
        QLinearGradient rise(QPointF(0, H - 260), QPointF(0, H));
        rise.setColorAt(0.0, Faded(accent, 0.0));
        rise.setColorAt(1.0, Faded(accent, 0.06));
        p.fillRect(bar, rise);
        Glow(p, bar, QPointF(S * 0.78, H + 8), 104, accent, 0.95);
        p.setClipping(false);
        p.end();

        /* A streak of light climbs from the line over the service to the edge,
           its glow mostly above it and fading with the distance */
        const QPointF along = far - bend;
        const qreal   length = std::hypot(along.x(), along.y());
        const QPointF dir = along / length, off(dir.y(), -dir.x());
        const int     right = std::min(w, (int)(S / 2.0));
        for(int y = std::max(0, (int)(H - FOOT - 260.0) / 2); y < h; y++)
        {
            QRgb* row = reinterpret_cast<QRgb*>(picture.scanLine(y));
            for(int x = 0; x < right; x++)
            {
                const QPointF at = QPointF(x * 2.0 + 1.0, y * 2.0 + 1.0) - bend;
                const qreal   s  = QPointF::dotProduct(at, dir), n = QPointF::dotProduct(at, off);
                const qreal   on = s >= 0.0 ? 0.72 + 0.28 * std::min(1.0, s / length) : 0.72 * std::exp(-s * s / 220.0);
                const qreal   k  = on * (n >= 0.0 ? 0.78 * std::exp(-n / 17.0) + 0.20 * std::exp(-n / 52.0)
                                                  : 0.34 * std::exp(n / 12.0)  + 0.13 * std::exp(n / 60.0));
                const auto    lit = [k](int under, int light) { return(under + (int)(k * light * (255 - under) / 255.0)); };
                row[x] = qRgb(lit(qRed(row[x]), accent.red()), lit(qGreen(row[x]), accent.green()), lit(qBlue(row[x]), accent.blue()));
            }
        }

        for(int y = 0; y < h; y++)
        {
            QRgb*        row  = reinterpret_cast<QRgb*>(picture.scanLine(y));
            const float* grey = &haze.grey[(size_t)y * w];
            const float* tint = &haze.tint[(size_t)y * w];
            for(int x = 0; x < w; x++)
            {
                const auto lit = [&](int under, float cool, int light) { return(std::min(255, under + (int)(grey[x] * cool + tint[x] * light))); };
                row[x] = qRgb(lit(qRed(row[x]), 0.90f, accent.red()), lit(qGreen(row[x]), 0.92f, accent.green()), lit(qBlue(row[x]), 1.08f, accent.blue()));
            }
        }

        /*-----------------------------------------------------*\
        | Half a step of grain keeps the dark gradients from    |
        | showing as bands                                      |
        \*-----------------------------------------------------*/
        uint32_t seed = 0x9E3779B9u;
        for(int y = 0; y < h; y++)
        {
            QRgb* row = reinterpret_cast<QRgb*>(picture.scanLine(y));
            for(int x = 0; x < w; x++)
            {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                const int grain = (int)(seed & 3u) - 1;
                auto      shift = [grain](int v) { return(std::clamp(v + (grain == 2 ? 0 : grain), 0, 255)); };
                row[x] = qRgb(shift(qRed(row[x])), shift(qGreen(row[x])), shift(qBlue(row[x])));
            }
        }

        return(picture);
    }
}

TrapShackBackdropItem::TrapShackBackdropItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    later.setSingleShot(true);
    later.setInterval(240);
    connect(&later, &QTimer::timeout, this, [this]() { Redraw(); });
    connect(this, &TrapShackBackdropItem::Changed, this, [this]() { if(!later.isActive()) later.start(); });
}

void TrapShackBackdropItem::geometryChange(const QRectF& now, const QRectF& before)
{
    setTextureSize(QSize(std::max(1, (int)now.width() / 2), std::max(1, (int)now.height() / 2)));
    QQuickPaintedItem::geometryChange(now, before);
    if(now.size() != before.size()) emit Changed();
}

TrapShackBackdropItem::Scene TrapShackBackdropItem::Now() const
{
    Scene scene;
    scene.size       = size();
    scene.ground     = ground;
    scene.side       = side;
    scene.accent     = accent;
    scene.accent2    = accent2;
    scene.side_width = sideWidth;
    return(scene);
}

static QSize Half(const QSizeF& size) { return(QSize((int)size.width() / 2, (int)size.height() / 2)); }

static QImage Finish(Scene& scene)
{
    const QSize half = Half(scene.size);
    if(!scene.haze || scene.haze->size != half) scene.haze = Smoke(half.width(), half.height());
    return(Draw(scene));
}

/*---------------------------------------------------------*\
| A new picture, off the interface's thread. Until it is    |
| ready the last one stays, stretched if the size changed   |
\*---------------------------------------------------------*/
void TrapShackBackdropItem::Redraw()
{
    if(Half(size()).isEmpty() || picture.isNull()) return;
    if(drawing)
    {
        again = true;
        return;
    }
    drawing = true;

    Scene scene = Now();
    scene.haze  = shown.haze;
    QPointer<TrapShackBackdropItem> self(this);
    QThreadPool::globalInstance()->start([self, scene]() mutable
    {
        const QImage made = Finish(scene);
        QMetaObject::invokeMethod(qApp, [self, scene, made]()
        {
            if(!self) return;
            self->picture = made;
            self->shown   = scene;
            self->drawing = false;
            self->update();
            if(std::exchange(self->again, false)) self->Redraw();
        });
    });
}

void TrapShackBackdropItem::paint(QPainter* painter)
{
    if(Half(size()).isEmpty()) return;

    if(picture.isNull())
    {
        shown   = Now();
        picture = Finish(shown);
    }

    const qreal   W = width(), H = height(), S = sideWidth;
    const Scene   now = Now();
    const QPointF bend = Bend(now), far = Far(now);
    const QColor& light = shown.accent;

    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter->drawImage(QRectF(0, 0, W, H), picture);

    /* The fine lines, at full size */
    painter->setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient climb(bend, far);
    climb.setColorAt(0.0, Faded(light.lighter(112), 0.55));
    climb.setColorAt(1.0, Faded(light.lighter(130), 1.0));
    painter->setPen(QPen(climb, 1.6));
    painter->drawLine(bend, far);
    QLinearGradient level(QPointF(24, 0), bend);
    level.setColorAt(0.0, QColor(255, 255, 255, 0));
    level.setColorAt(0.5, QColor(255, 255, 255, 70));
    level.setColorAt(1.0, Faded(light.lighter(112), 0.55));
    painter->setPen(QPen(level, 1.0));
    painter->drawLine(QPointF(24, bend.y()), bend);
    QLinearGradient wall(QPointF(0, 0), QPointF(0, H));
    wall.setColorAt(0.0, QColor(255, 255, 255, 10));
    wall.setColorAt(0.5, QColor(255, 255, 255, 26));
    wall.setColorAt(1.0, Faded(light, 0.30));
    painter->fillRect(QRectF(S - 1, 0, 1, H), wall);
}
