/*---------------------------------------------------------*\
| TrapShackHardwareArt.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackHardwareArt.h"
#include "TrapShackFrameClock.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackLogo.h"
#include "TrapShackSync.h"

#include <QHash>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QQuickWindow>
#include <QStringList>
#include <QThreadPool>
#include <QTransform>
#include <algorithm>
#include <cmath>

using namespace TrapShackArtCompose;

namespace
{
    /* Places written with the picture, as parts of its width and height */
    QPolygonF Places(const QImageReader& reader, const char* name)
    {
        QPolygonF         places;
        const QStringList at = reader.text(QLatin1String(name)).split(' ', Qt::SkipEmptyParts);
        for(int i = 0; i + 1 < at.size(); i += 2) places << QPointF(at[i].toDouble(), at[i + 1].toDouble());
        return(places);
    }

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

    QString Picture(const QString& model, const char* layer)
    {
        return(QStringLiteral(":/images/hw/%1/%2.png").arg(model, QLatin1String(layer)));
    }

    /*-----------------------------------------------------*\
    | The render's pictures, read into layers at their own  |
    | size. Only the size on screen is kept in memory       |
    \*-----------------------------------------------------*/
    Layers Load(const QString& model)
    {
        Layers layers;
        QImage base(Picture(model, "base")), seen(Picture(model, "emit")), glow(Picture(model, "glow"));
        if(base.isNull() || seen.isNull() || glow.isNull()) return(layers);
        const float scale   = glow.text(QStringLiteral("scale")).toFloat();
        const bool  squared = !seen.text(QStringLiteral("squared")).isEmpty();     /* faint light is kept finer than strong */
        base = base.convertToFormat(QImage::Format_ARGB32);
        seen = seen.convertToFormat(QImage::Format_RGB888);
        glow = glow.convertToFormat(QImage::Format_Grayscale8);

        layers.width  = base.width();
        layers.height = base.height();
        const size_t count = (size_t)layers.width * (size_t)layers.height;
        layers.base.resize(count);
        layers.cover.resize(count);
        layers.direct[0].resize(count);
        layers.direct[1].resize(count);

        for(int y = 0; y < layers.height; y++)
        {
            const QRgb*  row   = reinterpret_cast<const QRgb*>(base.constScanLine(y));
            const uchar* light = seen.constScanLine(y);
            for(int x = 0; x < layers.width; x++)
            {
                const size_t i  = (size_t)y * layers.width + x;
                const uchar* p  = light + x * 3;
                layers.base[i]      = Linear(qRed(row[x]));
                layers.cover[i]     = qAlpha(row[x]) / 255.0f;
                layers.direct[0][i] = Direct{ p[0], (uint8_t)(p[1] * PLACES / 256), squared ? p[2] * p[2] / 65025.0f : p[2] / 255.0f };
            }
        }

        const int w = glow.width() / 4, h = glow.height() / 3;
        for(int z = 0; z < ZONES; z++)
        {
            QImage g = glow.copy(z % 4 * w, z / 4 * h, w, h);
            bool   any = false;
            for(int y = 0; y < h && !any; y++) any = std::any_of(g.constScanLine(y), g.constScanLine(y) + w, [](uchar v) { return(v != 0); });
            if(!any) continue;

            g = g.scaled(layers.width, layers.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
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
        return(layers);
    }

    /* The same part at the same size on two pages is kept once */
    QHash<QString, std::weak_ptr<const Layers>>& Shared()
    {
        static QHash<QString, std::weak_ptr<const Layers>> shared;
        return(shared);
    }
}

TrapShackHardwareArtItem::TrapShackHardwareArtItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    connect(this, &TrapShackHardwareArtItem::Changed, this, [this]() { stale = true; UpdateTimer(); Repaint(); });
    connect(this, &QQuickItem::visibleChanged,        this, [this]() { UpdateTimer(); });
}

void TrapShackHardwareArtItem::SetModel(const QString& name)
{
    if(name == model) return;
    model  = name;
    layers.reset();
    frame  = QImage();
    wanted = QSize();

    QImageReader reader(Picture(model, "base"));
    const QSize  size = reader.size();
    if(!size.isEmpty()) aspect = (qreal)size.width() / size.height();

    screen = Places(reader, "screen");
    hubs.clear();
    const QPolygonF middles = Places(reader, "hubs");
    for(int i = 0; i + 2 < middles.size(); i += 3) hubs << QPolygonF({ middles[i], middles[i + 1], middles[i + 2] });

    emit ModelChanged();
    Repaint();
}

void TrapShackHardwareArtItem::UpdateTimer()
{
    const bool moving = animate && isVisible() && brightness > 0 && TrapShackGlowPreview::IsAnimated(effect);
    if(moving && !beat)      beat = connect(&TrapShackFrameClock::Get(), &TrapShackFrameClock::Calm, this, [this]() { stale = true; Repaint(); });
    else if(!moving && beat) disconnect(std::exchange(beat, {}));
}

/*---------------------------------------------------------*\
| Read the picture at a new size off the interface's        |
| thread, so opening a page or resizing never waits for it  |
\*---------------------------------------------------------*/
void TrapShackHardwareArtItem::Prepare(const QSize& size)
{
    if(size == wanted) return;
    wanted = size;

    const QString key = QStringLiteral("%1 %2x%3").arg(model).arg(size.width()).arg(size.height());
    if(LayersPtr ready = Shared().value(key).lock())
    {
        layers = ready;
        stale  = true;
        return;
    }

    QPointer<TrapShackHardwareArtItem> self(this);
    QThreadPool::globalInstance()->start([self, key, size, name = model]()
    {
        LayersPtr made = std::make_shared<const Layers>(Scale(Load(name), size.width(), size.height()));
        QMetaObject::invokeMethod(qApp, [self, key, size, name, made]()
        {
            if(!self || self->wanted != size || self->model != name) return;
            Shared()[key] = made;
            self->layers  = made;
            self->stale   = true;
            self->Repaint();
        });
    });
}

/*---------------------------------------------------------*\
| Each light's colour now, and each quarter's average       |
\*---------------------------------------------------------*/
void TrapShackHardwareArtItem::Light()
{
    Rgb lights[LIGHTS][PLACES];
    Rgb zones[ZONES];

    if(brightness > 0 && effect != EFFECT_OFF)
    {
        TrapShackLightingState state;
        state.effect     = effect;
        state.color      = ToRGBColor((unsigned int)color.red(), (unsigned int)color.green(), (unsigned int)color.blue());
        state.brightness = brightness;
        state.speed      = speed;
        state.reverse    = reverse;
        state.two_colors = second.alpha() > 0;
        state.second     = ToRGBColor((unsigned int)second.red(), (unsigned int)second.green(), (unsigned int)second.blue());
        const double t   = beat ? TrapShackGlowPreview::Now() : TrapShackGlowPreview::PosterTime(effect);
        const float  one = 4.0f / PLACES;

        for(int light = 0; light < LIGHTS; light++)
        {
            for(int p = 0; p < PLACES; p++)
            {
                const double along = (double)p / PLACES;
                RGBColor     c     = TrapShackSync::LedColor(state, t, (unsigned int)light, (unsigned int)p, (float)along);
                Rgb&         l     = lights[light][p];
                Rgb&         z     = zones[ZoneOf(light, along)];
                l = Rgb{ Linear((int)RGBGetRValue(c)), Linear((int)RGBGetGValue(c)), Linear((int)RGBGetBValue(c)) };
                z.r += l.r * one; z.g += l.g * one; z.b += l.b * one;
            }
        }
    }

    if(frame.width() != layers->width || frame.height() != layers->height)
    {
        frame = QImage(layers->width, layers->height, QImage::Format_ARGB32_Premultiplied);
    }
    Compose(*layers, zones, lights, reinterpret_cast<uint32_t*>(frame.bits()));
    stale = false;
}

/* The picture keeps its shape, in the middle: inside its place, or filling it */
QRectF TrapShackHardwareArtItem::Area(qreal width, qreal height) const
{
    const qreal w = rounded > 0.0 ? std::max(width, height * aspect) : std::min(width, height * aspect), h = w / aspect;
    return(QRectF((width - w) / 2.0, (height - h) / 2.0, w, h));
}

void TrapShackHardwareArtItem::paint(QPainter* painter)
{
    const QRectF area = Area(width(), height());
    const double dpr  = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    if(model.isEmpty() || area.width() < 16.0) return;

    Prepare(QSize((int)std::lround(area.width() * dpr), (int)std::lround(area.height() * dpr)));
    if(layers && layers->width > 0 && stale) Light();
    if(frame.isNull()) return;

    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    if(rounded > 0.0)
    {
        QBrush       fill(frame);
        QTransform   onto;
        QPainterPath place;
        onto.translate(area.x(), area.y());
        onto.scale(area.width() / frame.width(), area.height() / frame.height());
        fill.setTransform(onto);
        place.addRoundedRect(QRectF(0.0, 0.0, width(), height()), rounded, rounded);
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->fillPath(place, fill);
    }
    else
    {
        painter->drawImage(area, frame);
    }

    for(const QPolygonF& hub : hubs)
    {
        const auto   on    = [&area](const QPointF& p) { return(QPointF(area.x() + p.x() * area.width(), area.y() + p.y() * area.height())); };
        const QPointF middle = on(hub[0]), right = on(hub[1]) - middle, top = on(hub[2]) - middle;
        painter->save();
        painter->setTransform(QTransform(right.x(), right.y(), -top.x(), -top.y(), middle.x(), middle.y()), true);
        TrapShackLogoItem::Draw(painter, QRectF(-1.0, -1.0, 2.0, 2.0), TrapShackLogoItem::Fan, QColor(0xF2, 0xF3, 0xF5));
        painter->restore();
    }
}

QMatrix4x4 TrapShackHardwareArtItem::screenMatrix(qreal width, qreal height, qreal item_width, qreal item_height) const
{
    const QRectF area = Area(item_width, item_height);
    QPolygonF    to;
    for(const QPointF& p : screen) to << QPointF(area.x() + p.x() * area.width(), area.y() + p.y() * area.height());

    QTransform fit;
    const QPolygonF from({ QPointF(0, 0), QPointF(width, 0), QPointF(width, height), QPointF(0, height) });
    if(to.size() != 4 || width <= 0.0 || height <= 0.0 || !QTransform::quadToQuad(from, to, fit)) return(QMatrix4x4());
    return(QMatrix4x4(fit));
}
