/*---------------------------------------------------------*\
| TrapShackPcScene.cpp                                      |
|                                                           |
|   The Home page PC, drawn in 3D with a small camera.      |
|   Lit parts are drawn twice: once into the picture and    |
|   once into a small "glow" image that is blurred and      |
|   added on top, which is what makes them read as light.   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPcScene.h"
#include "TrapShackGlowPreview.h"
#include "TrapShackLighting.h"
#include "TrapShackSync.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QQuickWindow>
#include <QRadialGradient>
#include <QLinearGradient>
#include <QGuiApplication>
#include <algorithm>
#include <cmath>

namespace
{
    const double TAU = 6.283185307179586;

    struct V3 { double x, y, z; };
    inline V3     operator+(V3 a, V3 b)     { return(V3{ a.x + b.x, a.y + b.y, a.z + b.z }); }
    inline V3     operator-(V3 a, V3 b)     { return(V3{ a.x - b.x, a.y - b.y, a.z - b.z }); }
    inline V3     operator*(V3 a, double k) { return(V3{ a.x * k, a.y * k, a.z * k }); }
    inline double Dot(V3 a, V3 b)           { return(a.x * b.x + a.y * b.y + a.z * b.z); }
    inline V3     Cross(V3 a, V3 b)         { return(V3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }); }
    inline V3     Unit(V3 a)                { double l = std::sqrt(Dot(a, a)); return(a * (1.0 / l)); }

    /*-----------------------------------------------------*\
    | Separable box blur, twice, on a premultiplied image   |
    \*-----------------------------------------------------*/
    void BoxBlur(QImage& img, int r)
    {
        if(r < 1 || img.isNull()) return;
        const int w = img.width(), h = img.height();
        std::vector<uint32_t> tmp((size_t)std::max(w, h));

        for(int pass = 0; pass < 2; pass++)
        {
            for(int y = 0; y < h; y++)
            {
                uint32_t* row = reinterpret_cast<uint32_t*>(img.scanLine(y));
                int sa = 0, sr = 0, sg = 0, sb = 0, n = 0;
                for(int x = -r; x <= r; x++) { if(x >= 0 && x < w) { uint32_t c = row[x]; sa += c >> 24; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; n++; } }
                for(int x = 0; x < w; x++)
                {
                    tmp[x] = ((uint32_t)(sa / n) << 24) | ((uint32_t)(sr / n) << 16) | ((uint32_t)(sg / n) << 8) | (uint32_t)(sb / n);
                    int o = x - r, i = x + r + 1;
                    if(o >= 0)  { uint32_t c = row[o]; sa -= c >> 24; sr -= (c >> 16) & 255; sg -= (c >> 8) & 255; sb -= c & 255; n--; }
                    if(i < w)   { uint32_t c = row[i]; sa += c >> 24; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; n++; }
                }
                std::copy(tmp.begin(), tmp.begin() + w, row);
            }
            for(int x = 0; x < w; x++)
            {
                int sa = 0, sr = 0, sg = 0, sb = 0, n = 0;
                auto px = [&](int y) -> uint32_t& { return(reinterpret_cast<uint32_t*>(img.scanLine(y))[x]); };
                for(int y = -r; y <= r; y++) { if(y >= 0 && y < h) { uint32_t c = px(y); sa += c >> 24; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; n++; } }
                for(int y = 0; y < h; y++)
                {
                    tmp[y] = ((uint32_t)(sa / n) << 24) | ((uint32_t)(sr / n) << 16) | ((uint32_t)(sg / n) << 8) | (uint32_t)(sb / n);
                    int o = y - r, i = y + r + 1;
                    if(o >= 0)  { uint32_t c = px(o); sa -= c >> 24; sr -= (c >> 16) & 255; sg -= (c >> 8) & 255; sb -= c & 255; n--; }
                    if(i < h)   { uint32_t c = px(i); sa += c >> 24; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; n++; }
                }
                for(int y = 0; y < h; y++) px(y) = tmp[y];
            }
        }
    }

    /*-----------------------------------------------------*\
    | Everything one frame needs                            |
    \*-----------------------------------------------------*/
    struct Scene
    {
        QPainter*               p;          /* the picture      */
        QPainter*               e;          /* the glow layer   */
        double                  S, ox, oy;
        V3                      cam, fw, rt, up;
        double                  F;
        double                  t;
        bool                    lit;
        TrapShackLightingState  state;

        QPointF P(V3 v) const
        {
            V3     d  = v - cam;
            double zc = std::max(0.05, Dot(d, fw));
            double s  = F / zc * S * 0.5;
            return(QPointF(ox + S * 0.5 - Dot(d, rt) * s, oy + S * 0.5 - Dot(d, up) * s));
        }

        QPolygonF Poly(std::initializer_list<V3> pts) const
        {
            QPolygonF out;
            for(const V3& v : pts) out << P(v);
            return(out);
        }

        /* The light a device shows at a place on it */
        QColor Light(double pos, unsigned int dev, unsigned int led) const
        {
            if(!lit) return(QColor(0, 0, 0));
            RGBColor c = TrapShackSync::LedColor(state, t, dev, led, (float)(pos - std::floor(pos)));
            return(QColor(RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c)));
        }

        /* Toward white, in proportion to how bright it is (light through white plastic) */
        static QColor Lift(const QColor& c, double k, double a = 1.0)
        {
            double v = std::max({ c.redF(), c.greenF(), c.blueF() });
            double m = k * v;
            return(QColor::fromRgbF(c.redF() + (1 - c.redF()) * m, c.greenF() + (1 - c.greenF()) * m, c.blueF() + (1 - c.blueF()) * m, a));
        }

        static QColor A(QColor c, double a) { c.setAlphaF(std::clamp(a, 0.0, 1.0)); return(c); }

        void Fill(QPainter* q, const QPolygonF& poly, const QBrush& brush) const
        {
            q->setPen(Qt::NoPen);
            q->setBrush(brush);
            q->drawPolygon(poly);
        }

        void Outline(QPainter* q, const QPolygonF& poly, const QColor& c, double w) const
        {
            q->setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            q->setBrush(Qt::NoBrush);
            q->drawPolygon(poly);
        }

        void Line(QPainter* q, V3 a, V3 b, const QColor& c, double w, Qt::PenCapStyle cap = Qt::RoundCap) const
        {
            q->setPen(QPen(c, w, Qt::SolidLine, cap, Qt::RoundJoin));
            q->drawLine(P(a), P(b));
        }

        static V3 OnPlane(V3 c, V3 u, V3 v, double a, double r)
        {
            return(c + u * (std::cos(a) * r) + v * (std::sin(a) * r));
        }

        /*-------------------------------------------------*\
        | A fan: chamfered frame, blades glowing with the   |
        | effect round the ring, the bright inner ring and  |
        | dark hub, blade shadows turning, and light bars   |
        | on the frame's corners                            |
        \*-------------------------------------------------*/
        void Fan(V3 c, V3 u, V3 v, unsigned int dev, double turn, double size) const
        {
            const double R   = size / 2.0;
            const int    seg = 40;

            const double k = R, ch = R * 0.34;
            const double corners[8][2] = { {-k + ch, -k}, {k - ch, -k}, {k, -k + ch}, {k, k - ch}, {k - ch, k}, {-k + ch, k}, {-k, k - ch}, {-k, -k + ch} };
            V3        frame3[8];
            QPolygonF frame;
            for(int i = 0; i < 8; i++)
            {
                frame3[i] = c + u * corners[i][0] + v * corners[i][1];
                frame << P(frame3[i]);
            }
            Fill(p, frame, QColor(0x15, 0x15, 0x1C));
            Outline(p, frame, QColor(255, 255, 255, 22), std::max(1.0, S * 0.0012));

            /* The blades themselves, pale plastic, so the fan still reads when the light dips */
            {
                QPainterPath blades;
                QPolygonF o, in;
                for(int i = 0; i < 40; i++) o  << P(OnPlane(c, u, v, i / 40.0 * TAU, R * 0.93));
                for(int i = 0; i < 40; i++) in << P(OnPlane(c, u, v, i / 40.0 * TAU, R * 0.30));
                blades.addPolygon(o);
                blades.closeSubpath();
                blades.addPolygon(in);
                blades.closeSubpath();
                blades.setFillRule(Qt::OddEvenFill);
                p->setPen(Qt::NoPen);
                p->setBrush(QColor(44, 44, 54, 200));
                p->drawPath(blades);
            }

            /* Blades lit from the ring */
            QColor ring_colors[seg];
            for(int i = 0; i < seg; i++)
            {
                ring_colors[i] = Light((double)i / seg, dev, dev * 64 + i);
            }

            for(int i = 0; i < seg; i++)
            {
                double a0 = (double)i / seg * TAU, a1 = (i + 1.08) / seg * TAU;
                const QColor& col = ring_colors[i];
                QPolygonF outer = { P(OnPlane(c, u, v, a0, R * 0.93)), P(OnPlane(c, u, v, a1, R * 0.93)), P(OnPlane(c, u, v, a1, R * 0.30)), P(OnPlane(c, u, v, a0, R * 0.30)) };
                QPolygonF inner = { P(OnPlane(c, u, v, a0, R * 0.62)), P(OnPlane(c, u, v, a1, R * 0.62)), P(OnPlane(c, u, v, a1, R * 0.30)), P(OnPlane(c, u, v, a0, R * 0.30)) };
                const double vv = std::max({ col.redF(), col.greenF(), col.blueF() });
                if(lit) Fill(p, outer, Lift(col, 0.42, 0.58 * std::min(1.0, vv * 1.6)));
                if(lit)
                {
                    Fill(p, inner, Lift(col, 0.62, 0.34 * std::min(1.0, vv * 1.6)));
                    Fill(e, outer, A(col, 0.42));
                }
            }

            /* Blade shadows */
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(QColor(10, 10, 20, 70), std::max(1.0, S * 0.0035), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            for(int b = 0; b < 9; b++)
            {
                QPainterPath path;
                double a = turn + b * TAU / 9.0;
                for(int s = 0; s <= 6; s++)
                {
                    QPointF q = P(OnPlane(c, u, v, a + s * 0.12, R * (0.32 + s * 0.1)));
                    if(s == 0) path.moveTo(q); else path.lineTo(q);
                }
                p->drawPath(path);
            }

            /* The bright inner ring */
            for(int i = 0; i < seg; i++)
            {
                double a0 = (double)i / seg * TAU, a1 = (i + 1.12) / seg * TAU;
                const QColor& col = ring_colors[(i + seg / 2) % seg];
                QPolygonF band = { P(OnPlane(c, u, v, a0, R * 0.36)), P(OnPlane(c, u, v, a1, R * 0.36)), P(OnPlane(c, u, v, a1, R * 0.27)), P(OnPlane(c, u, v, a0, R * 0.27)) };
                Fill(p, band, QColor(60, 60, 70));
                if(lit) Fill(p, band, Lift(col, 0.55, std::min(1.0, std::max({ col.redF(), col.greenF(), col.blueF() }) * 1.6)));
                if(lit) Fill(e, band, Lift(col, 0.3));
            }

            QPolygonF hub;
            for(int i = 0; i < 24; i++) hub << P(OnPlane(c, u, v, i / 24.0 * TAU, R * 0.26));
            Fill(p, hub, QColor(0x0D, 0x0D, 0x14));
            Outline(p, hub, QColor(255, 255, 255, 26), std::max(1.0, S * 0.001));

            /* Light bars on the corners */
            for(int q = 0; q < 4; q++)
            {
                const V3& a = frame3[(q * 2 + 1) % 8];
                const V3& b = frame3[(q * 2 + 2) % 8];
                QColor col = ring_colors[(q * seg / 4 + seg / 8) % seg];
                Line(p, a, b, QColor(60, 60, 70), std::max(1.0, S * 0.0035));
                if(lit) Line(p, a, b, Lift(col, 0.4, 0.95 * std::min(1.0, std::max({ col.redF(), col.greenF(), col.blueF() }) * 1.6)), std::max(1.0, S * 0.0035));
                if(lit) Line(e, a, b, col, S * 0.006);
            }
        }

        /* A strip of LEDs along an edge */
        void Strip(V3 a, V3 b, int n, unsigned int dev, double width, double glow_width) const
        {
            for(int i = 0; i < n; i++)
            {
                V3     p0  = a + (b - a) * ((double)i / n);
                V3     p1  = a + (b - a) * ((double)(i + 1) / n);
                QColor col = Light((double)i / n, dev, dev * 64 + i);
                Line(p, p0, p1, QColor(48, 48, 58), width, Qt::FlatCap);
                if(lit) Line(p, p0, p1, Lift(col, 0.45, std::min(1.0, std::max({ col.redF(), col.greenF(), col.blueF() }) * 1.6)), width, Qt::FlatCap);
                if(lit && glow_width > 0) Line(e, p0, p1, col, glow_width, Qt::FlatCap);
            }
        }
    };
}

TrapShackPcSceneItem::TrapShackPcSceneItem(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    timer.setInterval(16);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this]() { update(); });
    connect(this, &TrapShackPcSceneItem::Changed, this, [this]() { UpdateTimer(); update(); });
    connect(this, &QQuickItem::visibleChanged,    this, [this]() { UpdateTimer(); });
    UpdateTimer();
}

void TrapShackPcSceneItem::UpdateTimer()
{
    bool moving = animate && isVisible() && ((brightness > 0 && TrapShackGlowPreview::IsAnimated(effect)) || rpm > 0);

    if(moving && !timer.isActive())       timer.start();
    else if(!moving && timer.isActive())  { timer.stop(); last_time = -1.0; }
}

void TrapShackPcSceneItem::paint(QPainter* painter)
{
    const double S = std::min(width(), height());
    if(S < 20) return;

    /*-----------------------------------------------------*\
    | Time and blade turn                                   |
    \*-----------------------------------------------------*/
    const bool   live = timer.isActive();
    const double now  = TrapShackGlowPreview::Now();
    if(live && last_time >= 0.0)
    {
        spin += std::min(0.1, now - last_time) * rpm / 60.0 * TAU * 0.22;
        spin  = std::fmod(spin, TAU * 9.0);
    }
    last_time = live ? now : -1.0;

    Scene sc;
    sc.S   = S;
    sc.ox  = (width() - S) / 2.0;
    sc.oy  = (height() - S) / 2.0;
    sc.cam = V3{ 1.60, 0.58, -1.40 };
    V3 tgt = V3{ 0.54, 0.50, 0.33 };
    sc.fw  = Unit(tgt - sc.cam);
    sc.rt  = Unit(Cross(sc.fw, V3{ 0, 1, 0 }));
    sc.up  = Cross(sc.rt, sc.fw);
    sc.F   = 2.05;
    sc.t   = live ? now : TrapShackGlowPreview::PosterTime(effect);
    sc.lit = brightness > 0 && effect != EFFECT_OFF;
    sc.state.effect     = effect;
    sc.state.color      = ToRGBColor((unsigned int)color.red(), (unsigned int)color.green(), (unsigned int)color.blue());
    sc.state.brightness = std::max(1, brightness);
    sc.state.speed      = speed;

    /* The glow layer, at half size */
    const int gw = std::max(8, (int)(width() / 2)), gh = std::max(8, (int)(height() / 2));
    if(glow.width() != gw || glow.height() != gh)
    {
        glow = QImage(gw, gh, QImage::Format_ARGB32_Premultiplied);
    }
    glow.fill(Qt::transparent);
    QPainter ep(&glow);
    ep.setRenderHint(QPainter::Antialiasing, true);
    ep.scale((double)gw / width(), (double)gh / height());

    sc.p = painter;
    sc.e = &ep;
    painter->setRenderHint(QPainter::Antialiasing, true);

    const double L = 1.12, H = 1.0, D = 0.66;
    const double y0 = 0.035, y1 = H;

    /*-----------------------------------------------------*\
    | Average light, for the wall and desk                  |
    \*-----------------------------------------------------*/
    QColor wall_a = sc.Light(0.25, 0, 3), wall_b = sc.Light(0.75, 1, 40);
    if(!sc.lit) { wall_a = QColor(70, 70, 84); wall_b = wall_a; }

    {
        QPointF c(sc.ox + S * 0.5, sc.oy + S * 0.47);
        QRadialGradient g(c, S * 0.5);
        g.setColorAt(0.0, Scene::A(wall_a, sc.lit ? 0.20 : 0.06));
        g.setColorAt(1.0, Scene::A(wall_a, 0.0));
        painter->fillRect(QRectF(0, 0, width(), height()), g);
    }
    {
        QPointF c = sc.P(V3{ L * 0.5, 0.0, D * 0.4 });
        painter->save();
        painter->translate(c);
        painter->scale(1.0, 0.30);
        const double fr = std::min(S * 0.5, std::min(c.x() - sc.ox, sc.ox + S - c.x()));
        QRadialGradient g(QPointF(0, 0), fr);
        g.setColorAt(0.0, Scene::A(wall_b, sc.lit ? 0.46 : 0.10));
        g.setColorAt(0.45, Scene::A(wall_a, sc.lit ? 0.14 : 0.03));
        g.setColorAt(1.0, Scene::A(wall_a, 0.0));
        painter->setPen(Qt::NoPen);
        painter->setBrush(g);
        painter->drawEllipse(QPointF(0, 0), fr, fr);
        painter->restore();
    }

    /* Reflection of the base strips in the desk */
    if(sc.lit)
    {
        painter->setOpacity(0.22);
        sc.Strip(V3{ 0, -0.03, 0 }, V3{ L, -0.03, 0 }, 24, 7, S * 0.006, 0);
        sc.Strip(V3{ L, -0.03, 0 }, V3{ L, -0.03, D }, 14, 8, S * 0.006, 0);
        painter->setOpacity(1.0);
    }

    /* Feet */
    const double feet[4][2] = { {0.06, 0.06}, {L - 0.14, 0.06}, {L - 0.14, D - 0.12}, {0.06, D - 0.12} };
    for(const auto& f : feet)
    {
        sc.Fill(painter, sc.Poly({ V3{f[0], 0, f[1]}, V3{f[0] + 0.08, 0, f[1]}, V3{f[0] + 0.08, y0, f[1]}, V3{f[0], y0, f[1]} }), QColor(6, 6, 8));
    }

    /*-----------------------------------------------------*\
    | Inside: back wall, floor, roof, rear panel            |
    \*-----------------------------------------------------*/
    sc.Fill(painter, sc.Poly({ V3{0, y0, D}, V3{L, y0, D}, V3{L, y1, D}, V3{0, y1, D} }), QColor(0x0C, 0x0C, 0x12));
    sc.Fill(painter, sc.Poly({ V3{0, y0, 0}, V3{L, y0, 0}, V3{L, y0, D}, V3{0, y0, D} }), QColor(0x0A, 0x0A, 0x0F));
    sc.Fill(painter, sc.Poly({ V3{0, y1, 0}, V3{L, y1, 0}, V3{L, y1, D}, V3{0, y1, D} }), QColor(0x0B, 0x0B, 0x10));
    sc.Fill(painter, sc.Poly({ V3{0, y0, 0}, V3{0, y0, D}, V3{0, y1, D}, V3{0, y1, 0} }), QColor(0x0E, 0x0E, 0x14));
    {
        QLinearGradient g(sc.P(V3{0, 0.5, D}), sc.P(V3{L, 0.5, D}));
        g.setColorAt(0.0, Scene::A(wall_a, sc.lit ? 0.08 : 0.02));
        g.setColorAt(1.0, Scene::A(wall_b, sc.lit ? 0.18 : 0.03));
        sc.Fill(painter, sc.Poly({ V3{0, y0, D}, V3{L, y0, D}, V3{L, y1, D}, V3{0, y1, D} }), g);
    }

    /* Motherboard with heatsinks and the chipset */
    const double mz = D - 0.01;
    sc.Fill(painter, sc.Poly({ V3{0.14, 0.30, mz}, V3{0.66, 0.30, mz}, V3{0.66, 0.88, mz}, V3{0.14, 0.88, mz} }), QColor(0x15, 0x15, 0x1D));
    sc.Outline(painter, sc.Poly({ V3{0.14, 0.30, mz}, V3{0.66, 0.30, mz}, V3{0.66, 0.88, mz}, V3{0.14, 0.88, mz} }), QColor(255, 255, 255, 20), std::max(1.0, S * 0.001));
    sc.Fill(painter, sc.Poly({ V3{0.17, 0.72, mz - 0.01}, V3{0.24, 0.72, mz - 0.01}, V3{0.24, 0.86, mz - 0.01}, V3{0.17, 0.86, mz - 0.01} }), QColor(0x1E, 0x1E, 0x27));
    sc.Fill(painter, sc.Poly({ V3{0.25, 0.80, mz - 0.01}, V3{0.42, 0.80, mz - 0.01}, V3{0.42, 0.86, mz - 0.01}, V3{0.25, 0.86, mz - 0.01} }), QColor(0x1E, 0x1E, 0x27));
    sc.Fill(painter, sc.Poly({ V3{0.50, 0.33, mz - 0.01}, V3{0.62, 0.33, mz - 0.01}, V3{0.62, 0.40, mz - 0.01}, V3{0.50, 0.40, mz - 0.01} }), QColor(0x1B, 0x1B, 0x23));
    for(int i = 0; i < 3; i++)
    {
        sc.Line(painter, V3{0.17, 0.50 + i * 0.025, mz}, V3{0.40 - i * 0.04, 0.50 + i * 0.025, mz}, QColor(255, 255, 255, 14), std::max(1.0, S * 0.0012));
    }

    /* RAM: two sticks with lit tops */
    for(int i = 0; i < 2; i++)
    {
        double x = 0.50 + i * 0.045, z0 = D - 0.02, z1 = D - 0.05;
        sc.Fill(painter, sc.Poly({ V3{x, 0.56, z0}, V3{x + 0.022, 0.56, z0}, V3{x + 0.022, 0.80, z0}, V3{x, 0.80, z0} }), QColor(0x1B, 0x1B, 0x23));
        sc.Fill(painter, sc.Poly({ V3{x, 0.56, z1}, V3{x + 0.022, 0.56, z1}, V3{x + 0.022, 0.80, z1}, V3{x, 0.80, z1} }), QColor(0x24, 0x24, 0x2E));
        for(int s = 0; s < 6; s++)
        {
            double a = 0.60 + s * 0.032, b = a + 0.032;
            QColor col = sc.Light(s / 6.0, 50 + i, 300 + i * 8 + s);
            sc.Line(painter, V3{x + 0.011, a, z1}, V3{x + 0.011, b, z1}, sc.lit ? Scene::Lift(col, 0.2, 0.8) : QColor(40, 40, 48), S * 0.0065);
            if(sc.lit) sc.Line(&ep, V3{x + 0.011, a, z1}, V3{x + 0.011, b, z1}, Scene::A(col, 0.85), S * 0.011);
        }
    }

    /* AIO pump with a screen showing your CPU temperature */
    {
        V3 pc = V3{ 0.32, 0.64, D - 0.08 };
        QPolygonF outer, inner;
        for(int i = 0; i < 36; i++) outer << sc.P(Scene::OnPlane(pc, V3{1, 0, 0}, V3{0, 1, 0}, i / 36.0 * TAU, 0.078));
        for(int i = 0; i < 36; i++) inner << sc.P(Scene::OnPlane(pc, V3{1, 0, 0}, V3{0, 1, 0}, i / 36.0 * TAU, 0.064));
        sc.Fill(painter, outer, QColor(0x10, 0x10, 0x18));
        sc.Outline(painter, outer, QColor(255, 255, 255, 34), std::max(1.0, S * 0.0015));
        sc.Fill(painter, inner, QColor(0x07, 0x07, 0x0C));
        QPolygonF ring;
        for(int i = 0; i < 48; i++)
        {
            double a0 = i / 48.0 * TAU, a1 = (i + 1.1) / 48.0 * TAU;
            QColor col = sc.Light(i / 48.0, 2, 200 + i);
            QPolygonF band = { sc.P(Scene::OnPlane(pc, V3{1,0,0}, V3{0,1,0}, a0, 0.064)), sc.P(Scene::OnPlane(pc, V3{1,0,0}, V3{0,1,0}, a1, 0.064)),
                               sc.P(Scene::OnPlane(pc, V3{1,0,0}, V3{0,1,0}, a1, 0.058)), sc.P(Scene::OnPlane(pc, V3{1,0,0}, V3{0,1,0}, a0, 0.058)) };
            sc.Fill(painter, band, sc.lit ? Scene::Lift(col, 0.35) : QColor(45, 45, 52));
            if(sc.lit) sc.Fill(&ep, band, col);
        }
        QPointF c = sc.P(pc);
        QFont f(QStringLiteral("Outfit"));
        f.setWeight(QFont::DemiBold);
        f.setPixelSize(std::max(7, (int)(S * (cpu_temp > 0 ? 0.030 : 0.024))));
        painter->setFont(f);
        painter->setPen(QColor(255, 255, 255, 225));
        QString text = cpu_temp > 0 ? QString::number(cpu_temp) + QChar(0x00B0) : QStringLiteral("TS");
        painter->drawText(QRectF(c.x() - S * 0.05, c.y() - S * 0.03, S * 0.10, S * 0.06), Qt::AlignCenter, text);
        if(cpu_temp > 0)
        {
            f.setPixelSize(std::max(6, (int)(S * 0.011)));
            f.setWeight(QFont::Medium);
            painter->setFont(f);
            painter->setPen(QColor(255, 255, 255, 120));
            painter->drawText(QRectF(c.x() - S * 0.05, c.y() - S * 0.045, S * 0.10, S * 0.02), Qt::AlignCenter, QStringLiteral("CPU"));
        }

        /* Tubes up to the radiator */
        painter->setBrush(Qt::NoBrush);
        for(int k = 0; k < 2; k++)
        {
            QPointF a = sc.P(V3{ 0.35 + k * 0.03, 0.70, D - 0.10 });
            QPointF m = sc.P(V3{ 0.75, 0.62, 0.15 });
            QPointF b = sc.P(V3{ 0.55 + k * 0.05, 0.95, 0.25 });
            QPainterPath tube;
            tube.moveTo(a);
            tube.quadTo(m, b);
            painter->setPen(QPen(QColor(0x0D, 0x0D, 0x12), S * 0.016, Qt::SolidLine, Qt::RoundCap));
            painter->drawPath(tube);
            painter->setPen(QPen(QColor(255, 255, 255, 18), S * 0.003, Qt::SolidLine, Qt::RoundCap));
            painter->drawPath(tube);
        }
    }

    /* Graphics card */
    {
        const double gx0 = 0.12, gx1 = 0.70, gy0 = 0.36, gy1 = 0.45, gz0 = 0.30, gz1 = D - 0.04;
        sc.Fill(painter, sc.Poly({ V3{gx0, gy1, gz0}, V3{gx1, gy1, gz0}, V3{gx1, gy1, gz1}, V3{gx0, gy1, gz1} }), QColor(0x1C, 0x1C, 0x24));
        QPolygonF face = sc.Poly({ V3{gx0, gy0, gz0}, V3{gx1, gy0, gz0}, V3{gx1, gy1, gz0}, V3{gx0, gy1, gz0} });
        QLinearGradient g(sc.P(V3{gx0, gy1, gz0}), sc.P(V3{gx0, gy0, gz0}));
        g.setColorAt(0.0, QColor(0x22, 0x22, 0x2A));
        g.setColorAt(1.0, QColor(0x14, 0x14, 0x1A));
        sc.Fill(painter, face, g);
        sc.Outline(painter, face, QColor(255, 255, 255, 22), std::max(1.0, S * 0.0012));
        sc.Fill(painter, sc.Poly({ V3{gx1, gy0, gz0}, V3{gx1, gy0, gz1}, V3{gx1, gy1, gz1}, V3{gx1, gy1, gz0} }), QColor(0x12, 0x12, 0x18));

        QPointF tl = sc.P(V3{ gx0 + 0.035, gy0 + 0.068, gz0 });
        QFont f(QStringLiteral("Outfit"));
        f.setWeight(QFont::Bold);
        f.setPixelSize(std::max(6, (int)(S * 0.019)));
        f.setLetterSpacing(QFont::AbsoluteSpacing, S * 0.002);
        painter->setFont(f);
        painter->setPen(QColor(255, 255, 255, 215));
        painter->drawText(tl, QStringLiteral("TRAPSHACK"));
        sc.Strip(V3{ gx0 + 0.03, gy0 + 0.014, gz0 - 0.001 }, V3{ gx1 - 0.03, gy0 + 0.014, gz0 - 0.001 }, 22, 4, S * 0.005, S * 0.010);
    }

    /*-----------------------------------------------------*\
    | Ten fans: bottom, top, the side stack and the rear    |
    \*-----------------------------------------------------*/
    const double FAN = 0.26;
    const double fx[3] = { 0.20, 0.48, 0.76 };
    for(int i = 0; i < 3; i++) sc.Fan(V3{ fx[i], y0 + 0.03, 0.33 }, V3{1, 0, 0}, V3{0, 0, 1},  10 + i, spin + i, FAN);
    for(int i = 0; i < 3; i++) sc.Fan(V3{ fx[i], y1 - 0.03, 0.33 }, V3{1, 0, 0}, V3{0, 0, -1}, 20 + i, -spin + i, FAN);
    const double fy[3] = { 0.22, 0.50, 0.78 };
    for(int i = 0; i < 3; i++) sc.Fan(V3{ L - 0.06, fy[i], 0.34 }, V3{0, 0, -1}, V3{0, 1, 0}, 30 + i, spin * 1.1 + i, FAN);
    sc.Fan(V3{ 0.03, 0.66, 0.33 }, V3{0, 0, 1}, V3{0, 1, 0}, 40, spin, FAN);

    /*-----------------------------------------------------*\
    | Glass: a tint and reflections on both panels          |
    \*-----------------------------------------------------*/
    {
        QLinearGradient g(sc.P(V3{0, 1, 0}), sc.P(V3{L, 0, 0}));
        g.setColorAt(0.00, QColor(255, 255, 255, 15));
        g.setColorAt(0.35, QColor(255, 255, 255, 0));
        g.setColorAt(0.60, QColor(255, 255, 255, 0));
        g.setColorAt(0.63, QColor(255, 255, 255, 9));
        g.setColorAt(0.68, QColor(255, 255, 255, 0));
        sc.Fill(painter, sc.Poly({ V3{0, y0, 0}, V3{L, y0, 0}, V3{L, y1, 0}, V3{0, y1, 0} }), g);
        QLinearGradient g2(sc.P(V3{L, 1, 0}), sc.P(V3{L, 0, D}));
        g2.setColorAt(0.0, QColor(255, 255, 255, 18));
        g2.setColorAt(1.0, QColor(255, 255, 255, 0));
        QPolygonF front = sc.Poly({ V3{L, y0, 0}, V3{L, y0, D}, V3{L, y1, D}, V3{L, y1, 0} });
        sc.Fill(painter, front, g2);
        sc.Fill(painter, front, QColor(8, 8, 14, 50));
    }

    /*-----------------------------------------------------*\
    | Frame: dark rails, the pillarless glass corner, and   |
    | light strips along the top and bottom edges           |
    \*-----------------------------------------------------*/
    const QColor rail(5, 5, 7);
    const double rw = S * 0.012;
    sc.Line(painter, V3{0, y1, 0}, V3{L, y1, 0}, rail, rw);
    sc.Line(painter, V3{L, y1, 0}, V3{L, y1, D}, rail, rw);
    sc.Line(painter, V3{0, y1, 0}, V3{0, y1, D}, rail, rw);
    sc.Line(painter, V3{0, y1, D}, V3{L, y1, D}, rail, rw);
    sc.Line(painter, V3{0, y0, 0}, V3{L, y0, 0}, rail, rw);
    sc.Line(painter, V3{L, y0, 0}, V3{L, y0, D}, rail, rw);
    sc.Line(painter, V3{0, y0, 0}, V3{0, y0, D}, rail, rw);
    sc.Line(painter, V3{0, y0, 0}, V3{0, y1, 0}, rail, S * 0.016);
    sc.Line(painter, V3{L, y0, D}, V3{L, y1, D}, rail, S * 0.016);
    sc.Line(painter, V3{L, y0, 0}, V3{L, y1, 0}, QColor(255, 255, 255, 26), std::max(1.0, S * 0.002));

    sc.Strip(V3{0, y1 + 0.004, 0}, V3{L, y1 + 0.004, 0}, 30, 5, S * 0.0035, S * 0.010);
    sc.Strip(V3{L, y1 + 0.004, 0}, V3{L, y1 + 0.004, D}, 18, 6, S * 0.0035, S * 0.010);
    sc.Strip(V3{0, y0 - 0.004, 0}, V3{L, y0 - 0.004, 0}, 30, 7, S * 0.0035, S * 0.010);
    sc.Strip(V3{L, y0 - 0.004, 0}, V3{L, y0 - 0.004, D}, 18, 8, S * 0.0035, S * 0.010);

    ep.end();

    /*-----------------------------------------------------*\
    | Bloom: a wide soft glow and a tight one, added on top |
    \*-----------------------------------------------------*/
    if(sc.lit)
    {
        glow_small = glow.scaled(std::max(4, gw / 4), std::max(4, gh / 4), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        BoxBlur(glow_small, std::max(1, (int)(S / 150.0)));
        BoxBlur(glow, std::max(1, (int)(S / 320.0)));

        painter->save();
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->setCompositionMode(QPainter::CompositionMode_Plus);
        painter->setOpacity(0.85);
        painter->drawImage(QRectF(0, 0, width(), height()), glow_small);
        painter->setOpacity(0.65);
        painter->drawImage(QRectF(0, 0, width(), height()), glow);
        painter->restore();
    }
}
