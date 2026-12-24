/*---------------------------------------------------------*\
| TrapShackShellArt.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackShellArt.h"
#include "TrapShackWordmark.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

/* For every point: how grey the metal is, how much of the accent falls on it,
   and how much white there is in the middle of a line of light. 0 to 1 */
struct TrapShackShellArtItem::Light
{
    struct Point { float grey = 0.0f, tint = 0.0f, core = 0.0f; };
    int                 width = 0, height = 0;
    std::vector<Point>  points;
};

namespace
{
    using Light = TrapShackShellArtItem::Light;

    /* Draws on a Light in the units the interface was designed in */
    class Bench
    {
    public:
        Bench(Light& light_, qreal scale_) : light(light_), k((float)scale_), w((float)(light_.width / scale_)), h((float)(light_.height / scale_)) {}

        float Width() const     { return(w); }
        float Height() const    { return(h); }
        void  Mirror(bool on)   { mirrored = on; }

        /* A flat piece of metal between corners in order (convex), its shade going from one point to another */
        void Plate(std::initializer_list<QPointF> corners, QPointF from, float shade_from, QPointF to, float shade_to)
        {
            const std::vector<QPointF> c = Placed(corners);
            const QPointF a = At(from), way = At(to) - a;
            const double  far = way.x() * way.x() + way.y() * way.y();
            double        turn = 0.0;
            for(size_t i = 0; i < c.size(); i++) turn += c[i].x() * c[(i + 1) % c.size()].y() - c[(i + 1) % c.size()].x() * c[i].y();
            Each(c, 1.0f, [&](Light::Point& point, float x, float y)
            {
                double out = -1e9;
                for(size_t i = 0; i < c.size(); i++)
                {
                    const QPointF side = c[(i + 1) % c.size()] - c[i];
                    const double  d = ((x - c[i].x()) * side.y() - (y - c[i].y()) * side.x()) / std::hypot(side.x(), side.y());
                    out = std::max(out, turn > 0.0 ? d : -d);
                }
                const float cover = (float)std::clamp(0.5 - out * k, 0.0, 1.0);
                if(cover <= 0.0f) return;
                const float along = (float)std::clamp(((x - a.x()) * way.x() + (y - a.y()) * way.y()) / far, 0.0, 1.0);
                const float smooth = along * along * (3.0f - 2.0f * along);
                point.grey += (shade_from + (shade_to - shade_from) * smooth - point.grey) * cover;
            });
        }

        /* A thin edge of metal catching the light: its strength at both ends, and how much of that is the accent */
        void Edge(QPointF from, QPointF to, float strength_from, float strength_to, float accent = 0.0f)
        {
            const QPointF a = At(from), b = At(to), way = b - a;
            const double  length = std::hypot(way.x(), way.y());
            Each({ a, b }, 2.0f, [&](Light::Point& point, float x, float y)
            {
                const double along = ((x - a.x()) * way.x() + (y - a.y()) * way.y()) / length;
                if(along < 0.0 || along > length) return;
                const double off = std::fabs((x - a.x()) * way.y() - (y - a.y()) * way.x()) / length;
                const float  v   = (float)std::clamp(1.0 - off * std::min(k, 1.4f), 0.0, 1.0) * (strength_from + (strength_to - strength_from) * (float)(along / length));
                point.grey += v * (1.0f - accent);
                point.tint += v * accent;
            });
        }

        /*-------------------------------------------------*\
        | A line of light: brightest at peak (0 to 1 along  |
        | it), falling off over before and after. It spills |
        | reach far to its left as it goes, side 1, to its  |
        | right, -1, or both ways, 0                        |
        \*-------------------------------------------------*/
        struct Shine { float peak, before, after, reach, strength, core; int side; };
        void Beam(QPointF from, QPointF to, const Shine& s)
        {
            const QPointF a = At(from), b = At(to), way = b - a;
            const double  length = std::hypot(way.x(), way.y());
            const int     side   = mirrored ? -s.side : s.side;
            Each({ a, b }, s.reach * 1.6f, [&](Light::Point& point, float x, float y)
            {
                const double along = ((x - a.x()) * way.x() + (y - a.y()) * way.y()) / length;
                const double left  = ((x - a.x()) * way.y() - (y - a.y()) * way.x()) / length;
                const double past  = along < 0.0 ? -along : along > length ? along - length : 0.0;
                const float  d     = (float)std::hypot(left, past);
                const float  t     = (float)std::clamp(along / length, 0.0, 1.0) - s.peak;
                const float  away  = t < 0.0f ? -t / s.before : t / s.after;
                const float  here  = s.strength * std::exp(-away * away);
                if(here < 0.002f) return;
                const bool   dark  = side != 0 && left * side < 0.0;
                const float  reach = dark ? s.reach * 0.16f : s.reach;
                const float  far   = d / reach;
                point.tint += here * (0.74f * std::exp(-far * 6.0f) + 0.34f * std::exp(-far * far * 5.0f) * (dark ? 0.4f : 1.0f));
                if(past > 0.0) return;
                const float  line  = std::clamp(1.55f - d * std::min(k, 1.6f), 0.0f, 1.0f);
                point.tint += here * line;
                point.core += here * here * line * s.core;
            });
        }

        /* A soft pool of light, wide and high */
        void Pool(QPointF centre, float wide, float high, float strength)
        {
            const QPointF c = At(centre);
            Each({ c - QPointF(wide, high), c + QPointF(wide, high) }, 0.0f, [&](Light::Point& point, float x, float y)
            {
                const float dx = (x - (float)c.x()) / wide, dy = (y - (float)c.y()) / high, far = dx * dx + dy * dy;
                if(far < 1.0f) point.tint += strength * (1.0f - far) * (1.0f - far) * std::exp(-far * 1.6f);
            });
        }

    private:
        QPointF At(QPointF p) const { return(mirrored ? QPointF(w - p.x(), p.y()) : p); }

        std::vector<QPointF> Placed(std::initializer_list<QPointF> corners) const
        {
            std::vector<QPointF> out;
            for(const QPointF& c : corners) out.push_back(At(c));
            return(out);
        }

        template<class Paint> void Each(const std::vector<QPointF>& round, float room, Paint paint)
        {
            double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
            for(const QPointF& p : round)
            {
                x0 = std::min(x0, p.x()); x1 = std::max(x1, p.x());
                y0 = std::min(y0, p.y()); y1 = std::max(y1, p.y());
            }
            const int left = std::max(0, (int)((x0 - room) * k)), right = std::min(light.width,  (int)((x1 + room) * k) + 1);
            const int top  = std::max(0, (int)((y0 - room) * k)), foot  = std::min(light.height, (int)((y1 + room) * k) + 1);
            for(int y = top; y < foot; y++)
                for(int x = left; x < right; x++) paint(light.points[(size_t)y * light.width + x], (x + 0.5f) / k, (y + 0.5f) / k);
        }

        Light&  light;
        float   k, w, h;
        bool    mirrored = false;
    };

    void DrawHeader(Bench& b)
    {
        const float w = b.Width(), h = b.Height(), foot = h - 1.0f;
        /* A band of graphite and two lines of light lean across it, clear of the buttons on the right */
        const float x = w - 676.0f;
        /* In a small window the title reaches under them, so they go dark */
        const float lit = std::clamp((x - 480.0f) / 200.0f, 0.0f, 1.0f);
        b.Plate({ { x - 620, 0 }, { x - 167, 0 }, { x - 247, foot }, { x - 700, foot } }, { x - 620, 40 }, 0.012f, { x - 200, 30 }, 0.082f);
        b.Edge({ x - 167, 0 }, { x - 247, foot }, 0.16f, 0.05f);
        b.Beam({ x, 0 }, { x - 82, foot }, { 1.0f, 0.72f, 0.5f, 78.0f, 0.92f * lit, 0.95f, -1 });
        b.Beam({ x + 31, 0 }, { x - 57, foot }, { 0.0f, 1.0f, 1.1f, 10.0f, 0.42f * lit, 0.0f, -1 });
        b.Edge({ 0, foot }, { w, foot }, 0.17f, 0.15f);
        b.Beam({ x - 230, foot }, { x + 40, foot }, { 0.55f, 0.27f, 0.22f, 12.0f, 0.3f + 0.7f * lit, 0.75f, 0 });
    }

    /* Measured from its foot: the lines climb to its right edge */
    void DrawSide(Bench& b)
    {
        const float w = b.Width(), h = b.Height();
        const auto at = [&](float from_right, float up) { return(QPointF(w - from_right, h - up)); };
        b.Edge(at(0, 306), at(68, 240), 0.10f, 0.0f);
        b.Plate({ at(131, 89), at(0, 214), at(0, 162), at(74, 89) }, at(131, 100), 0.022f, at(0, 190), 0.070f);
        b.Edge(at(131, 89), at(0, 214), 0.15f, 0.03f);
        b.Edge(at(74, 89), at(0, 162), 0.10f, 0.42f, 0.7f);
        b.Beam(at(0, 241), at(97, 148), { 0.86f, 0.62f, 0.8f, 74.0f, 0.95f, 0.95f, -1 });
        b.Beam(at(97, 148), at(168, 148), { 0.0f, 1.0f, 0.95f, 44.0f, 0.82f, 0.75f, -1 });
        b.Beam(at(168, 148), at(214, 105), { 0.0f, 1.0f, 0.55f, 26.0f, 0.36f, 0.0f, -1 });
    }

    void DrawHomeBanner(Bench& b)
    {
        const float w = b.Width(), h = b.Height();
        b.Plate({ { 0, 0 }, { w, 0 }, { w, h }, { 0, h } }, { w / 2, 0 }, 0.062f, { w / 2, h }, 0.022f);
        for(bool right : { false, true })
        {
            b.Mirror(right);
            b.Plate({ { 0, 0 }, { 42, 0 }, { 191, h }, { 0, h } }, { 0, h }, 0.016f, { 110, 40 }, 0.046f);
            b.Plate({ { 42, 0 }, { 130, 0 }, { 223, 91 }, { 133, 91 } }, { 124, 6 }, 0.026f, { 100, 96 }, 0.300f);
            b.Plate({ { 133, 91 }, { 223, 91 }, { 283, h }, { 191, h } }, { 170, 91 }, 0.012f, { 240, h }, 0.040f);
            b.Edge({ 187, 101 }, { 233, h }, 0.0f, 0.09f);
            b.Edge({ 42, 0 }, { 133, 91 }, 0.10f, 0.95f);
            b.Edge({ 133, 91 }, { 210, 91 }, 1.0f, 0.10f, 0.55f);
            b.Edge({ 2, 82 }, { 75, h }, 0.12f, 0.80f, 0.45f);
            b.Plate({ { 130, 0 }, { 152, 0 }, { 298, h }, { 283, h } }, { 140, 0 }, 0.030f, { 290, h }, 0.018f);
            b.Beam({ 130, 0 }, { 283, h }, { 0.30f, 0.9f, 0.85f, 13.0f, 0.34f, 0.0f, 1 });
            b.Edge({ 349, 108 }, { 389, h }, 0.24f, 0.13f);
            b.Beam({ 152, 0 }, { 255, 108 }, { 0.93f, 0.44f, 0.6f, 74.0f, 0.98f, 1.0f, 1 });
            b.Beam({ 152, 0 }, { 255, 108 }, { 0.0f, 1.0f, 1.6f, 9.0f, 0.38f, 0.0f, 1 });
            b.Beam({ 255, 108 }, { 349, 108 }, { 0.0f, 1.0f, 0.72f, 40.0f, 0.86f, 0.9f, 1 });
        }
        b.Mirror(false);
        const float line = h - 24.0f;
        b.Beam({ w / 2 - 288, line }, { w / 2 + 288, line }, { 0.5f, 0.30f, 0.30f, 19.0f, 1.0f, 1.0f, 0 });
        b.Pool({ w / 2, line + 6 }, 270, 36, 0.60f);
        b.Pool({ w / 2 - 66, 0 }, 170, 9, 0.42f);
    }

    void DrawBanner(Bench& b)
    {
        const float w = b.Width(), h = b.Height(), up = h - 105.0f;
        b.Plate({ { 0, 0 }, { w, 0 }, { w, h }, { 0, h } }, { w / 2, 0 }, 0.026f, { w / 2, h }, 0.012f);
        for(bool right : { false, true })
        {
            b.Mirror(right);
            b.Plate({ { 0, 0 }, { 117, 0 }, { 218, h }, { 0, h } }, { 0, 20 }, 0.022f, { 150, h }, 0.052f);
            b.Plate({ { 36, 0 }, { 110, 0 }, { 184, 72 + up }, { 116, 72 + up } }, { 104, 4 }, 0.018f, { 84, 76 + up }, 0.230f);
            b.Edge({ 36, 0 }, { 116, 72 + up }, 0.08f, 0.85f);
            b.Edge({ 116, 72 + up }, { 184, 72 + up }, 0.80f, 0.08f, 0.3f);
            b.Edge({ 2, 28 + up }, { 78, h }, 0.05f, 0.50f, 0.2f);
            b.Plate({ { 131, 0 }, { 236, 0 }, { 338, h }, { 240, h }, { 222, 87 + up } }, { 180, 60 }, 0.012f, { 310, h }, 0.040f);
            b.Edge({ 236, 0 }, { 338, h }, 0.17f, 0.12f);
            b.Beam({ 117, 0 }, { 218, h }, { 0.25f, 0.6f, 0.9f, 12.0f, 0.36f, 0.0f, 1 });
            b.Beam({ 131, 0 }, { 222, 87 + up }, { 0.90f, 0.52f, 0.6f, 62.0f, 0.98f, 1.0f, 1 });
            b.Beam({ 131, 0 }, { 222, 87 + up }, { 0.0f, 1.0f, 1.4f, 9.0f, 0.42f, 0.0f, 1 });
            b.Beam({ 222, 87 + up }, { 318, 87 + up }, { 0.0f, 1.0f, 0.66f, 34.0f, 0.86f, 0.9f, 1 });
        }
        b.Mirror(false);
        const float line = h - 7.0f;
        b.Beam({ w / 2 - 270, line }, { w / 2 + 270, line }, { 0.5f, 0.24f, 0.24f, 13.0f, 1.0f, 1.0f, 0 });
        b.Pool({ w / 2, line + 2 }, 230, 24, 0.42f);
        b.Pool({ w / 2 - 66, 0 }, 150, 7, 0.34f);
    }

    void DrawStage(Bench& b)
    {
        const float w = b.Width(), h = b.Height(), floor = h - 44.0f;
        const float near = std::min(w, 700.0f), mid = w - near * 0.54f;      /* the cooler stands at the right of a wide one */
        b.Plate({ { 0, 0 }, { w, 0 }, { w, h }, { 0, h } }, { 0, 0 }, 0.034f, { w * 0.6f, h }, 0.010f);
        b.Plate({ { 0, floor - 86 }, { 84, floor }, { 0, floor } }, { 0, floor }, 0.050f, { 60, floor - 60 }, 0.024f);
        b.Plate({ { 0, 58 }, { floor - 58, floor }, { 84, floor }, { 0, floor - 86 } }, { 0, 80 }, 0.024f, { 150, floor }, 0.056f);
        b.Edge({ 0, floor - 86 }, { 84, floor }, 0.06f, 0.34f, 0.6f);
        b.Edge({ 0, 58 }, { floor - 58, floor }, 0.10f, 0.05f);
        const float x = w - 84.0f;
        b.Plate({ { x - 90, 0 }, { x, 0 }, { x - floor, floor }, { x - floor - 90, floor } }, { x - 60, 0 }, 0.030f, { x - 60, 60 }, 0.110f);
        b.Edge({ x, 0 }, { x - floor, floor }, 0.24f, 0.02f);
        b.Beam({ w - 2, 8 }, { w - floor + 8, floor }, { 0.44f, 0.34f, 0.30f, 58.0f, 0.88f, 0.9f, -1 });
        b.Pool({ mid - near * (w > near ? 0.10f : 0.24f), h * 0.36f }, near * (w > near ? 0.36f : 0.20f), h * 0.52f, 0.30f);
        b.Plate({ { 0, floor }, { w, floor }, { w, h }, { 0, h } }, { 0, floor }, 0.026f, { 0, h }, 0.008f);
        b.Edge({ 0, floor }, { w, floor }, 0.05f, 0.05f);
        b.Pool({ mid - 40, h - 2 }, near * 0.42f, 40, 0.42f);
        b.Beam({ mid - near * 0.36f, h - 1 }, { mid + near * 0.02f, h - 1 }, { 0.34f, 0.24f, 0.5f, 20.0f, 0.92f, 0.8f, 0 });
        b.Beam({ w - near * 0.30f, h - 1 }, { w - near * 0.04f, h - 1 }, { 0.5f, 0.24f, 0.24f, 15.0f, 0.82f, 0.7f, 0 });
    }

    std::shared_ptr<const Light> Work(TrapShackShellArtItem::Part part, const QSize& size, qreal scale)
    {
        auto light    = std::make_shared<Light>();
        light->width  = size.width();
        light->height = size.height();
        light->points.resize((size_t)size.width() * (size_t)size.height());
        Bench bench(*light, scale);
        switch(part)
        {
            case TrapShackShellArtItem::Header:     DrawHeader(bench);      break;
            case TrapShackShellArtItem::Side:       DrawSide(bench);        break;
            case TrapShackShellArtItem::Banner:     DrawBanner(bench);      break;
            case TrapShackShellArtItem::HomeBanner: DrawHomeBanner(bench);  break;
            case TrapShackShellArtItem::Stage:      DrawStage(bench);       break;
        }
        return(light);
    }

    /* Half a step of grain keeps the dark parts from showing as bands */
    QImage Coloured(const Light& light, const QColor& accent)
    {
        QImage         picture(light.width, light.height, QImage::Format_RGB32);
        const float    r = accent.redF() * 255.0f, g = accent.greenF() * 255.0f, b = accent.blueF() * 255.0f;
        uint32_t       seed = 0x9E3779B9u;
        for(int y = 0; y < light.height; y++)
        {
            QRgb* row = reinterpret_cast<QRgb*>(picture.scanLine(y));
            for(int x = 0; x < light.width; x++)
            {
                const Light::Point& p = light.points[(size_t)y * light.width + x];
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                const float under = p.grey * 255.0f + (float)(seed & 0xFFu) / 256.0f;
                const float tint  = std::min(p.tint, 1.0f), white = std::min(p.core, 1.0f) * 0.94f;
                const auto  part  = [&](float light_of) { const float v = under * (1.0f - tint * 0.7f) + light_of * tint; return(std::clamp((int)(v + (255.0f - v) * white), 0, 255)); };
                row[x] = qRgb(part(r), part(g), part(b));
            }
        }
        return(picture);
    }
}

TrapShackShellArtItem::TrapShackShellArtItem(QQuickItem* parent) : TrapShackPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TrapShackShellArtItem::Changed, this, [this]() { Repaint(); });
}

void TrapShackShellArtItem::paint(QPainter* p)
{
    const QRectF r(0, 0, width(), height());
    const qreal  dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const QSize  size((int)std::lround(r.width() * dpr), (int)std::lround(r.height() * dpr));
    if(size.width() < 8 || size.height() < 8 || unit <= 0.0) return;

    if(!light || light->width != size.width() || light->height != size.height() || lit_part != part || lit_unit != unit)
    {
        light    = Work(part, size, unit * dpr);
        lit_part = part;
        lit_unit = unit;
        picture  = QImage();
    }
    if(picture.isNull() || lit_accent != accent)
    {
        picture    = Coloured(*light, accent);
        lit_accent = accent;
    }

    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    if(radius <= 0.0)
    {
        p->drawImage(r, picture);
        return;
    }

    const QRectF edge = r.adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath shape;
    shape.addRoundedRect(edge, radius, radius);
    QBrush brush(picture);
    brush.setTransform(QTransform::fromScale(1.0 / dpr, 1.0 / dpr));
    p->fillPath(shape, brush);

    if(part != Stage)
    {
        /* Its capitals, a little over the line of light */
        const bool   home = part == HomeBanner;
        const qreal  cap  = (home ? 50.0 : 45.0) * unit, y = (home ? 35.0 : 26.0) * unit;
        TrapShackWordmarkItem::Draw(p, QRectF(0, y, width(), cap), TrapShackWordmarkItem::OneLine, accent);
    }
    QLinearGradient line(r.topLeft(), r.bottomLeft());
    line.setColorAt(0.0, QColor(255, 255, 255, 66));
    line.setColorAt(0.5, QColor(255, 255, 255, 36));
    line.setColorAt(1.0, QColor(255, 255, 255, 50));
    p->strokePath(shape, QPen(line, 1.0));
}
