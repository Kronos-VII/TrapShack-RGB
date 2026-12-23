/*---------------------------------------------------------*\
| artrender.cpp                                             |
|                                                           |
|   Renders the app's hardware pictures once, offline,      |
|   with a small path tracer, into layers the app adds up   |
|   live in your lighting's colours. For each model:        |
|                                                           |
|     base.png     the part with its lights off under soft  |
|                  studio light, cut out (alpha)            |
|     glow.png     twelve tiles, 4 x 3: the light each      |
|                  quarter of each light throws on the part |
|     emit.png     which light each pixel shows directly:   |
|                  red = light, green = place along it,     |
|                  blue = how much of it shows              |
|                                                           |
|   Light adds up, so base + sum(colour x glow) + the lit   |
|   parts is the hardware as it looks in those colours.     |
|   Every material is grey, so each picture is grey too.    |
|                                                           |
|   Build and run with artrender/build.cmd                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackArtCompose.h"

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QString>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <thread>
#include <vector>

namespace
{
    const double PI  = 3.14159265358979323846;
    const double TAU = 2.0 * PI;

    struct V
    {
        double x = 0, y = 0, z = 0;
    };
    V      operator+(V a, V b)      { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    V      operator-(V a, V b)      { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    V      operator*(V a, double k) { return { a.x * k, a.y * k, a.z * k }; }
    V      operator-(V a)           { return { -a.x, -a.y, -a.z }; }
    double Dot(V a, V b)            { return a.x * b.x + a.y * b.y + a.z * b.z; }
    V      Cross(V a, V b)          { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    double Len(V a)                 { return std::sqrt(Dot(a, a)); }
    V      Unit(V a)                { return a * (1.0 / Len(a)); }
    V      Abs(V a)                 { return { std::fabs(a.x), std::fabs(a.y), std::fabs(a.z) }; }
    V      Max0(V a)                { return { std::max(a.x, 0.0), std::max(a.y, 0.0), std::max(a.z, 0.0) }; }

    struct Rng
    {
        std::mt19937_64 gen;
        std::uniform_real_distribution<double> dist{ 0.0, 1.0 };
        explicit Rng(uint64_t seed) : gen(seed) {}
        double operator()() { return dist(gen); }
    };

    /*-----------------------------------------------------*\
    | Materials: all grey, so light keeps its colour        |
    \*-----------------------------------------------------*/
    struct Material
    {
        double albedo;      /* diffuse reflectance                 */
        double f0;          /* reflectance straight on             */
        double rough;       /* 0 mirror .. 1 matte                 */
    };
    enum Mat { BODY, METAL, EDGE, PCB, PLASTIC, BLADE, SCREEN, DIFFUSER, SLOT, KEYCAP, MAT_COUNT };
    const Material MATS[MAT_COUNT] =
    {
        { 0.018, 0.12, 0.34 },  /* BODY: black anodised aluminium     */
        { 0.040, 0.34, 0.30 },  /* METAL: dark gunmetal               */
        { 0.060, 0.60, 0.26 },  /* EDGE: machined, polished edge      */
        { 0.022, 0.04, 0.50 },  /* PCB                                */
        { 0.022, 0.08, 0.42 },  /* PLASTIC                            */
        { 0.095, 0.03, 0.48 },  /* BLADE: smoky translucent           */
        { 0.003, 0.04, 0.05 },  /* SCREEN: glossy black               */
        { 0.120, 0.04, 0.90 },  /* DIFFUSER: frosted plastic          */
        { 0.004, 0.03, 0.60 },  /* SLOT: deep black recess            */
        { 0.040, 0.05, 0.50 },  /* KEYCAP                             */
    };

    /*-----------------------------------------------------*\
    | Lights. Each is a tube: a ring or a straight line.    |
    | A part has up to three; each quarter of one is a zone |
    | of its own, so a rainbow keeps its colours in the     |
    | light it throws                                       |
    \*-----------------------------------------------------*/
    using TrapShackArtCompose::ZONES;
    using TrapShackArtCompose::ZoneOf;

    struct Light
    {
        int    dev;
        bool   ring;
        V      c, u, v, n;      /* ring: centre and its plane          */
        double R;               /* ring radius                         */
        V      a, b;            /* line ends                           */
        double r;               /* tube radius                         */
        double power = 1;       /* how much more light it throws       */
        double Length() const   { return ring ? TAU * R : Len(b - a); }
        double U(V p) const
        {
            if(ring)
            {
                double ang = std::atan2(Dot(p - c, v), Dot(p - c, u));
                return (ang < 0 ? ang + TAU : ang) / TAU;
            }
            V ab = b - a;
            return std::clamp(Dot(p - a, ab) / Dot(ab, ab), 0.0, 1.0);
        }
        void Sample(double s, V& p, V& tangent) const
        {
            if(ring)
            {
                double ang = s * TAU;
                p       = c + u * (std::cos(ang) * R) + v * (std::sin(ang) * R);
                tangent = u * -std::sin(ang) + v * std::cos(ang);
                return;
            }
            p       = a + (b - a) * s;
            tangent = Unit(b - a);
        }
    };
    std::vector<Light> lights;

    /*-----------------------------------------------------*\
    | Shapes                                                |
    \*-----------------------------------------------------*/
    enum Kind { BOX, CHAMFER, FANFRAME, ROTOR, TORUS, CAPSULE, CYLINDER, ELLIPSOID };
    struct Shape
    {
        Kind   kind;
        int    mat;             /* or -1 - light index                 */
        V      c, u, v, n;      /* centre and local axes               */
        V      half;            /* half sizes (local)                  */
        double r;               /* rounding / tube radius              */
        double R;               /* torus radius / fan bore             */
        V      a, b;            /* capsule ends                        */
        V      lo, hi;          /* bounds                              */
        double ridge;           /* height of fine diagonal ridges      */
    };
    std::vector<Shape> shapes;

    V Local(const Shape& s, V p)
    {
        V d = p - s.c;
        return { Dot(d, s.u), Dot(d, s.v), Dot(d, s.n) };
    }

    double RoundBox(V p, V half, double r)
    {
        V q = Abs(p) - half + V{ r, r, r };
        return Len(Max0(q)) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0) - r;
    }

    double Ridges(const Shape& s, V q) { return s.ridge > 0 ? s.ridge * std::sin((q.x + q.y) * 190.0) : 0.0; }

    double Distance(const Shape& s, V p)
    {
        switch(s.kind)
        {
        case BOX:
            return RoundBox(Local(s, p), s.half, s.r);
        case CHAMFER:
        {
            /* A box with its four corners cut at 45 degrees; R is the cut */
            V q = Local(s, p);
            double cut = (std::fabs(q.x) + std::fabs(q.y) - (s.half.x + s.half.y - s.R)) * 0.70710678;
            return (std::max(RoundBox(q, s.half, s.r), cut) - Ridges(s, q)) * (s.ridge > 0 ? 0.8 : 1.0);
        }
        case ROTOR:
        {
            /* Seven wide, swept, pitched blades from the hub's edge (r) to the tips (R) */
            V q = Local(s, p);
            double rad = std::sqrt(q.x * q.x + q.y * q.y);
            const double step = TAU / 7;
            double along = std::clamp((rad - s.r) / (s.R - s.r), 0.0, 1.0);
            double ang = std::atan2(q.y, q.x) + 0.95 * along * along;
            ang -= step * std::round(ang / step);
            const double wide = step * (0.45 + 0.04 * along);
            /* The blades next to it reach over this one, so they count too */
            double blade = 1e9;
            for(int i = -1; i <= 1; i++)
            {
                const double own  = ang + i * step;
                const double face = std::fabs(q.z - own * rad * 0.42) * 0.80 - 0.0016;
                blade = std::min(blade, std::max(face, (std::fabs(own) - wide) * rad));
            }
            return std::max(blade, std::max(s.r - rad, rad - s.R)) * 0.55;
        }
        case ELLIPSOID:
        {
            /* Flat at R below the middle */
            V q = Local(s, p);
            V k{ q.x / s.half.x, q.y / s.half.y, q.z / s.half.z };
            V g{ k.x / s.half.x, k.y / s.half.y, k.z / s.half.z };
            double k0 = Len(k), k1 = Len(g);
            double d = k1 > 1e-9 ? k0 * (k0 - 1.0) / k1 : -1.0;
            return std::max(d, -q.y - s.R) * 0.8;
        }
        case FANFRAME:
        {
            V q = Local(s, p);
            double outer = RoundBox(q, s.half, s.r);
            double bore  = std::sqrt(q.x * q.x + q.y * q.y) - s.R;
            return std::max(outer, -bore);
        }
        case TORUS:
        {
            V q = Local(s, p);
            double a = std::sqrt(q.x * q.x + q.y * q.y) - s.R;
            return std::sqrt(a * a + q.z * q.z) - s.r;
        }
        case CAPSULE:
        {
            V pa = p - s.a, ba = s.b - s.a;
            double h = std::clamp(Dot(pa, ba) / Dot(ba, ba), 0.0, 1.0);
            const V off = pa - ba * h;
            return Len(off) - s.r;
        }
        case CYLINDER:
        {
            V q = Local(s, p);
            double dr = std::sqrt(q.x * q.x + q.y * q.y) - s.R;
            double dz = std::fabs(q.z) - s.half.z;
            return std::min(std::max(dr, dz), 0.0) + Len(Max0(V{ dr, dz, 0 })) - s.r;
        }
        }
        return 1e9;
    }

    void Bound(Shape& s)
    {
        if(s.kind == CAPSULE)
        {
            s.lo = { std::min(s.a.x, s.b.x) - s.r - 0.003, std::min(s.a.y, s.b.y) - s.r, std::min(s.a.z, s.b.z) - s.r };
            s.hi = { std::max(s.a.x, s.b.x) + s.r + 0.003, std::max(s.a.y, s.b.y) + s.r, std::max(s.a.z, s.b.z) + s.r };
            return;
        }
        V ext = s.half + V{ s.ridge, s.ridge, s.ridge };
        if(s.kind == TORUS)    ext = { s.R + s.r, s.R + s.r, s.r };
        if(s.kind == ROTOR)    ext = { s.R, s.R, 0.25 * s.R };
        if(s.kind == CYLINDER) ext = { s.R + s.r, s.R + s.r, s.half.z + s.r };
        V e = Abs(s.u) * ext.x + Abs(s.v) * ext.y + Abs(s.n) * ext.z;
        e = e + V{ 0.004, 0.004, 0.004 };
        s.lo = s.c - e;
        s.hi = s.c + e;
    }

    void Capsule(V a, V b, double r, int mat)
    {
        Shape s{};
        s.kind = CAPSULE; s.mat = mat; s.a = a; s.b = b; s.r = r;
        Bound(s); shapes.push_back(s);
    }

    void LineLight(int dev, V a, V b, double r)
    {
        Light l{};
        l.dev = dev; l.ring = false; l.a = a; l.b = b; l.r = r;
        lights.push_back(l);
        Capsule(a, b, r, -(int)lights.size());
    }

    void RingLight(int dev, V c, V u, V v, double R, double r)
    {
        Light l{};
        l.dev = dev; l.ring = true; l.c = c; l.u = u; l.v = v; l.n = Cross(u, v); l.R = R; l.r = r;
        lights.push_back(l);
        Shape s{};
        s.kind = TORUS; s.mat = -(int)lights.size(); s.c = c; s.u = u; s.v = v; s.n = l.n; s.R = R; s.r = r;
        Bound(s); shapes.push_back(s);
    }

    void Add(Kind kind, int mat, V c, V half, double r, double R = 0.0, V u = { 1, 0, 0 }, V v = { 0, 1, 0 }, double ridge = 0.0)
    {
        Shape s{};
        s.ridge = ridge;
        s.kind = kind; s.mat = mat; s.c = c; s.half = half; s.r = r; s.R = R;
        s.u = u; s.v = v; s.n = Cross(u, v);
        Bound(s); shapes.push_back(s);
    }

    /* A light outside the picture: it only colours the part's edges */
    void EdgeLight(int dev, V a, V b, double r)
    {
        Light l{};
        l.dev = dev; l.ring = false; l.a = a; l.b = b; l.r = r;
        lights.push_back(l);
    }

    /*-----------------------------------------------------*\
    | The models. The viewer is towards -z                  |
    \*-----------------------------------------------------*/
    struct Camera { V from, to; double focal; double aspect; };
    Camera camera;

    void Fan(V c, double R)
    {
        const double T = R * 0.48, front = c.z - T / 2;
        Add(FANFRAME, PLASTIC, c, { R, R, T / 2 }, R * 0.06, R * 0.93);
        Add(ROTOR, BLADE, c, {}, R * 0.30, R * 0.90);
        Add(CYLINDER, BODY, c - V{ 0, 0, T * 0.16 }, { 0, 0, T * 0.20 }, R * 0.03, R * 0.30);
        for(double x : { -1.0, 1.0 }) for(double y : { -1.0, 1.0 })
        {
            Add(CYLINDER, SLOT, { c.x + x * R * 0.85, c.y + y * R * 0.85, front }, { 0, 0, R * 0.004 }, R * 0.004, R * 0.060);
            Capsule({ c.x + x * R * 0.97, c.y + y * R * 0.62, front }, { c.x + x * R * 0.62, c.y + y * R * 0.97, front }, R * 0.008, SLOT);
        }
        Add(CYLINDER, PLASTIC, c + V{ 0, 0, T * 0.44 }, { 0, 0, T * 0.02 }, R * 0.01, R * 0.93);
    }

    bool Build(const char* name)
    {
        const auto is = [name](const char* n) { return std::strcmp(name, n) == 0; };

        if(is("gpu"))
        {
            Add(CHAMFER, BODY, { 0, 0, 0.10 }, { 0.80, 0.31, 0.10 }, 0.016, 0.10);
            Add(CHAMFER, METAL, { 0, 0, -0.002 }, { 0.785, 0.295, 0.008 }, 0.004, 0.10);
            for(int i = 0; i < 3; i++) Fan({ (i - 1) * 0.505, 0, -0.030 }, 0.235);
            Add(BOX, EDGE, { -0.82, -0.02, 0.10 }, { 0.008, 0.36, 0.10 }, 0.003);
            LineLight(0, { -0.62, 0.322, 0.05 }, { 0.62, 0.322, 0.05 }, 0.011);
            LineLight(1, { -0.375, -0.262, -0.014 }, { 0.375, -0.262, -0.014 }, 0.008);
            camera = { { -1.05, 0.62, -2.50 }, { 0.0, -0.005, 0 }, 5.3, 1.8 };
        }
        else if(is("hub"))
        {
            /* A slim box with sockets along its top and bottom */
            Add(CHAMFER, METAL, { 0, 0, 0.040 }, { 0.700, 0.165, 0.050 }, 0.010, 0.03);
            Add(CHAMFER, BODY, { 0, 0, -0.012 }, { 0.660, 0.125, 0.006 }, 0.004, 0.02, { 1, 0, 0 }, { 0, 1, 0 }, 0.0012);
            for(double up : { -1.0, 1.0 }) for(int i = 0; i < 6; i++)
            {
                const double x = -0.56 + i * 0.224;
                Add(BOX, PLASTIC, { x, up * 0.190, 0.040 }, { 0.074, 0.030, 0.034 }, 0.006);
                for(int k = 0; k < 4; k++) Capsule({ x - 0.048 + k * 0.032, up * 0.215, 0.030 }, { x - 0.048 + k * 0.032, up * 0.262, 0.030 }, 0.006, EDGE);
            }
            Add(CYLINDER, EDGE, { 0, 0, -0.020 }, { 0, 0, 0.004 }, 0.003, 0.034);
            LineLight(0, { -0.540, 0, -0.021 }, { -0.070, 0, -0.021 }, 0.005);
            LineLight(1, { 0.070, 0, -0.021 }, { 0.540, 0, -0.021 }, 0.005);
            camera = { { -0.40, 0.40, -2.60 }, { 0.0, 0.0, 0.02 }, 5.2, 1.8 };
        }
        else if(is("strip"))
        {
            for(int i = 0; i < 3; i++)
            {
                const double y = (1 - i) * 0.19, z = i * -0.10;
                Add(BOX, METAL, { 0, y, z }, { 0.70, 0.040, 0.030 }, 0.008);
                for(double x : { -0.71, 0.71 }) Add(BOX, EDGE, { x, y, z }, { 0.012, 0.044, 0.034 }, 0.006);
                LineLight(i, { -0.67, y, z - 0.030 }, { 0.67, y, z - 0.030 }, 0.020);
            }
            camera = { { -1.10, 0.75, -2.30 }, { 0.0, 0.0, -0.1 }, 5.6, 1.8 };
        }
        else if(is("keyboard"))
        {
            Add(BOX, BODY, { 0, -0.030, 0 }, { 0.80, 0.030, 0.29 }, 0.014);
            for(int row = 0; row < 5; row++)
            {
                const double z = 0.215 - row * 0.105;
                for(int k = 0; k < 14; k++)
                {
                    if(row == 4 && k > 3 && k < 9) continue;
                    Add(BOX, KEYCAP, { -0.715 + k * 0.110, 0.028, z }, { 0.044, 0.022, 0.042 }, 0.012);
                }
                if(row == 4) Add(BOX, KEYCAP, { -0.055, 0.028, z }, { 0.264, 0.022, 0.042 }, 0.012);
            }
            for(int i = 0; i < 4; i++) LineLight(i % 3, { -0.76, 0.004, 0.1625 - i * 0.105 }, { 0.76, 0.004, 0.1625 - i * 0.105 }, 0.0060);
            camera = { { -0.80, 1.55, -2.00 }, { 0.0, -0.02, -0.01 }, 5.4, 1.8 };
        }
        else if(is("mouse"))
        {
            Add(ELLIPSOID, BODY, { 0, 0, 0 }, { 0.20, 0.17, 0.36 }, 0, 0.055);
            for(int i = 0; i < 12; i++)
            {
                /* The seam between the two buttons, along the curve of the shell */
                const auto at = [](int k) { const double z = -0.02 - k * 0.026; return V{ 0, 0.17 * std::sqrt(1 - z * z / (0.36 * 0.36)), z }; };
                Capsule(at(i), at(i + 1), 0.0035, SLOT);
            }
            Add(CYLINDER, METAL, { 0, 0.125, -0.20 }, { 0, 0, 0.016 }, 0.006, 0.042, { 0, 1, 0 }, { 0, 0, 1 });
            RingLight(0, { 0, -0.050, 0.06 }, { 1, 0, 0 }, { 0, 0, 1 }, 0.194, 0.009);
            RingLight(1, { 0, 0.125, -0.20 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.045, 0.006);
            camera = { { -0.95, 0.85, -1.60 }, { 0.0, 0.02, 0.0 }, 6.6, 1.6 };
        }
        else return false;
        return true;
    }

    /*-----------------------------------------------------*\
    | Ray tests                                             |
    \*-----------------------------------------------------*/
    double BoxDistance(V p, V lo, V hi)
    {
        V q = Max0(V{ std::max(lo.x - p.x, p.x - hi.x), std::max(lo.y - p.y, p.y - hi.y), std::max(lo.z - p.z, p.z - hi.z) });
        return Len(q);
    }

    double Scene(V p, int& which)
    {
        double best = 1e9;
        which = -1;
        for(size_t i = 0; i < shapes.size(); i++)
        {
            const Shape& s = shapes[i];
            if(BoxDistance(p, s.lo, s.hi) > best) continue;
            double d = Distance(s, p);
            if(d < best) { best = d; which = (int)i; }
        }
        return best;
    }

    bool March(V o, V d, double tmax, double& t, int& which)
    {
        t = 0.0;
        for(int i = 0; i < 400 && t < tmax; i++)
        {
            double dist = Scene(o + d * t, which);
            if(dist < 0.00025) return true;
            t += dist * 0.9;
        }
        return false;
    }

    V Normal(V p)
    {
        const double e = 0.0003;
        int w;
        V a{ 1, -1, -1 }, b{ -1, -1, 1 }, c{ -1, 1, -1 }, k{ 1, 1, 1 };
        V n = a * Scene(p + a * e, w) + b * Scene(p + b * e, w) + c * Scene(p + c * e, w) + k * Scene(p + k * e, w);
        return Unit(n);
    }

    /*-----------------------------------------------------*\
    | Studio light: a big soft key light above and in front,|
    | a rim light behind, and a little fill everywhere      |
    \*-----------------------------------------------------*/
    struct Softbox { V dir; double cos_max; double radiance; };
    const Softbox SOFTBOXES[4] =
    {
        { Unit(V{ 0.25, 0.90, -0.50 }), std::cos(0.46), 4.6 },
        { Unit(V{ -0.95, 0.28, 0.10 }), std::cos(0.42), 3.2 },
        { Unit(V{ 0.95, 0.15, 0.15 }),  std::cos(0.34), 2.4 },
        { Unit(V{ -0.40, 0.55, -0.80 }), std::cos(0.30), 0.8 },
    };
    double Ambient(V d)  { return 0.012 + 0.024 * std::max(0.0, d.y); }

    double Sky(V d, bool boxes)
    {
        double l = Ambient(d);
        if(boxes) for(const Softbox& s : SOFTBOXES) if(Dot(d, s.dir) > s.cos_max) l += s.radiance;
        return l;
    }

    /*-----------------------------------------------------*\
    | Light from the zone tubes                             |
    \*-----------------------------------------------------*/
    const double EMISSION = 34.0;
    const double FIREFLY  = 4.0;      /* the most one sample adds: keeps the grain down */

    bool Visible(V o, V d, double dist)
    {
        double t;
        int w;
        return !March(o, d, dist, t, w);
    }

    /* One sample of the light a quarter of one light throws at a point (diffuse, albedo 1) */
    double ZoneLight(int zone, V x, V n, Rng& rng)
    {
        const int dev = zone / 4, quarter = zone % 4;
        double total = 0;
        for(const Light& l : lights) if(l.dev == dev) total += l.Length() / 4;
        if(total <= 0) return 0;
        double pick = rng() * total;
        size_t k = 0;
        for(size_t i = 0; i < lights.size(); i++)
        {
            if(lights[i].dev != dev) continue;
            k = i;
            pick -= lights[i].Length() / 4;
            if(pick <= 0) break;
        }
        const Light& l = lights[k];
        V p, tangent;
        l.Sample((quarter + rng()) / 4, p, tangent);
        V w = p - x;
        double dist = Len(w);
        V dir = w * (1.0 / dist);
        double cos_x = Dot(n, dir);
        if(cos_x <= 0) return 0;
        double sin_a = Len(Cross(dir, tangent));
        double reach = dist - l.r * 2.5;
        if(reach <= 0) return 0;
        if(!Visible(x + n * 0.0008, dir, reach)) return 0;
        double d2 = std::max(dist * dist, 16 * l.r * l.r);
        return EMISSION * l.power * (2 * l.r) * sin_a * cos_x / d2 * total / PI;
    }

    double SoftboxLight(V x, V n, Rng& rng)
    {
        double sum = 0;
        for(const Softbox& s : SOFTBOXES)
        {
            /* A direction inside the softbox's cone */
            double cz = 1 - rng() * (1 - s.cos_max), sz = std::sqrt(std::max(0.0, 1 - cz * cz)), ph = rng() * TAU;
            V a = std::fabs(s.dir.x) < 0.9 ? V{ 1, 0, 0 } : V{ 0, 1, 0 };
            V t = Unit(Cross(a, s.dir)), b = Cross(s.dir, t);
            V dir = t * (sz * std::cos(ph)) + b * (sz * std::sin(ph)) + s.dir * cz;
            double cos_x = Dot(n, dir);
            if(cos_x <= 0) continue;
            if(!Visible(x + n * 0.0008, dir, 4.0)) continue;
            double pdf = 1.0 / (TAU * (1 - s.cos_max));
            sum += s.radiance * cos_x / PI / pdf;
        }
        return sum;
    }

    V CosineDir(V n, Rng& rng)
    {
        double r1 = rng(), r2 = rng();
        double ph = TAU * r1, sr = std::sqrt(r2);
        V a = std::fabs(n.x) < 0.9 ? V{ 1, 0, 0 } : V{ 0, 1, 0 };
        V t = Unit(Cross(a, n)), b = Cross(n, t);
        return Unit(t * (std::cos(ph) * sr) + b * (std::sin(ph) * sr) + n * std::sqrt(1 - r2));
    }

    V InSphere(Rng& rng)
    {
        for(;;)
        {
            V p{ rng() * 2 - 1, rng() * 2 - 1, rng() * 2 - 1 };
            if(Dot(p, p) < 1) return p;
        }
    }

    V Reflect(V d, V n) { return d - n * (2 * Dot(d, n)); }

    /*-----------------------------------------------------*\
    | One path from the camera                              |
    \*-----------------------------------------------------*/
    struct Sample
    {
        bool   hit = false;     /* the part, not the empty page around it */
        double base = 0;
        double glow[ZONES] = {};
        int    dev = -1;        /* the light seen straight on, if any  */
        double u = 0;
        double seen = 0;
    };

    Sample Trace(V o, V d, Rng& rng)
    {
        Sample out;
        double thr = 1.0;
        bool   primary = true;
        bool   diffuse = false;     /* the last bounce was diffuse */

        for(int bounce = 0; bounce < 6; bounce++)
        {
            double t;
            int    which = -1;
            if(!March(o, d, 6.0, t, which))
            {
                if(!primary) out.base += thr * Sky(d, !diffuse);
                break;
            }
            out.hit = true;

            V p = o + d * t, n = Normal(p);
            if(Dot(n, d) > 0) n = -n;
            const Shape&    s     = shapes[(size_t)which];
            const int       light = s.mat < 0 ? -s.mat - 1 : -1;
            const Material& m     = MATS[light >= 0 ? (int)DIFFUSER : s.mat];

            /* A light seen straight on keeps its own colour, light by
               light, so it stays out of the zone's averaged glow. Seen
               in a reflection it joins that glow */
            if(light >= 0)
            {
                const Light& l = lights[(size_t)light];
                const double u = l.U(p);
                if(primary)       { out.dev = l.dev; out.u = u; out.seen = 1.0; }
                else if(!diffuse) out.glow[ZoneOf(l.dev, u)] += std::min(FIREFLY, thr * EMISSION);
            }
            primary = false;

            /* Smoky blades let half the light through to the other side */
            if(s.mat == BLADE && rng() < 0.5) n = -n;

            double c = std::max(0.0, Dot(-d, n));
            double f = m.f0 + (1 - m.f0) * std::pow(1 - c, 5);
            if(rng() < f)
            {
                V r = Reflect(d, n);
                r = Unit(r + InSphere(rng) * (m.rough * m.rough));
                if(Dot(r, n) <= 0) break;
                d = r;
                diffuse = false;
            }
            else
            {
                thr *= m.albedo;
                V x = p + n * 0.0012;
                out.base += thr * SoftboxLight(x, n, rng);
                for(int z = 0; z < ZONES; z++) out.glow[z] += std::min(FIREFLY, thr * ZoneLight(z, x, n, rng));
                d = CosineDir(n, rng);
                diffuse = true;
            }
            o = p + n * 0.0016;

            if(bounce >= 2)
            {
                double keep = std::min(0.9, thr * 4);
                if(rng() > keep) break;
                thr /= keep;
            }
        }
        return out;
    }

    int ToByte(double v) { return std::clamp((int)std::lround(v * 255.0), 0, 255); }
    double Srgb(double l) { l = std::max(0.0, l); return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1 / 2.4) - 0.055; }
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    if(argc < 3 || !Build(argv[2]))
    {
        std::fprintf(stderr, "usage: artrender <out folder> <gpu|hub|strip|keyboard|mouse> [width] [samples]\n");
        return 2;
    }
    const QString out = QString::fromLocal8Bit(argv[1]) + "/" + argv[2];
    QDir().mkpath(out);
    const int W   = (argc > 3 ? std::atoi(argv[3]) : 560) / 2 * 2;
    const int HH  = (int)std::lround(W / camera.aspect / 2) * 2;
    const int SPP = argc > 4 ? std::atoi(argv[4]) : 384;

    const V fw = Unit(camera.to - camera.from), rt = Unit(Cross(V{ 0, 1, 0 }, fw)), up = Cross(fw, rt);

    std::vector<double> base((size_t)W * HH), cover((size_t)W * HH), glow((size_t)W * HH * ZONES);
    std::vector<uint8_t> direct((size_t)W * HH * 3);
    std::atomic<int> next{ 0 };

    auto work = [&]()
    {
        for(;;)
        {
            int y = next++;
            if(y >= HH) return;
            Rng rng(0x9E3779B97F4A7C15ull * (uint64_t)(y + 1));
            for(int x = 0; x < W; x++)
            {
                const size_t i = (size_t)y * W + x;
                double b = 0, hits = 0, g[ZONES] = {};
                double vote[3] = {}, uc[3] = {}, us[3] = {};
                for(int s = 0; s < SPP; s++)
                {
                    double a = (x + rng() - W * 0.5) / (HH * 0.5) / camera.focal;
                    double c = (HH * 0.5 - y - rng()) / (HH * 0.5) / camera.focal;
                    Sample smp = Trace(camera.from, Unit(fw + rt * a + up * c), rng);
                    if(!smp.hit)
                    {
                        if(s == 15 && hits <= 0) break;     /* the empty page around the part */
                        continue;
                    }
                    hits += 1;
                    b    += std::min(0.8, smp.base);
                    for(int z = 0; z < ZONES; z++) g[z] += smp.glow[z];
                    if(smp.dev >= 0)
                    {
                        vote[smp.dev] += smp.seen;
                        uc[smp.dev]   += smp.seen * std::cos(smp.u * TAU);
                        us[smp.dev]   += smp.seen * std::sin(smp.u * TAU);
                    }
                }
                if(hits <= 0) continue;
                /* Colours are the part's own; the alpha says how much of the pixel it fills */
                cover[i] = hits / SPP;
                base[i]  = b / hits;
                for(int z = 0; z < ZONES; z++) glow[i * ZONES + z] = g[z] / hits;
                int dev = (int)(std::max_element(vote, vote + 3) - vote);
                if(vote[dev] > 0)
                {
                    double ang = std::atan2(us[dev], uc[dev]);
                    if(ang < 0) ang += TAU;
                    direct[i * 3 + 0] = (uint8_t)dev;
                    direct[i * 3 + 1] = (uint8_t)std::min(255, (int)(ang / TAU * 256));
                    direct[i * 3 + 2] = (uint8_t)ToByte(vote[dev] / hits);
                }
            }
        }
    };
    std::vector<std::thread> pool;
    unsigned int threads = std::max(1u, std::thread::hardware_concurrency());
    for(unsigned int i = 0; i < threads; i++) pool.emplace_back(work);
    for(std::thread& th : pool) th.join();

    /*-----------------------------------------------------*\
    | Write the pictures                                    |
    \*-----------------------------------------------------*/
    QImage bimg(W, HH, QImage::Format_ARGB32);
    for(int y = 0; y < HH; y++) for(int x = 0; x < W; x++)
    {
        const size_t i = (size_t)y * W + x;
        const int    v = ToByte(Srgb(base[i]));
        bimg.setPixel(x, y, qRgba(v, v, v, ToByte(cover[i])));
    }
    bimg.save(out + "/base.png");

    QImage eimg(W, HH, QImage::Format_RGB888);
    for(int y = 0; y < HH; y++) std::copy(&direct[(size_t)y * W * 3], &direct[(size_t)y * W * 3] + W * 3, eimg.scanLine(y));
    eimg.save(out + "/emit.png");

    /* Glow at half size: it is soft, and the four pixels average away the grain */
    const int GW = W / 2, GH = HH / 2;
    QImage gimg(GW * 4, GH * 3, QImage::Format_Grayscale8);
    std::vector<double> half((size_t)GW * GH * ZONES);
    for(int z = 0; z < ZONES; z++) for(int y = 0; y < GH; y++) for(int x = 0; x < GW; x++)
    {
        double v = 0;
        for(int k = 0; k < 4; k++) v += glow[((size_t)(y * 2 + k / 2) * W + x * 2 + k % 2) * ZONES + z];
        half[((size_t)z * GH + y) * GW + x] = v / 4;
    }
    std::vector<double> sorted = half;
    const size_t at = sorted.size() * 9995 / 10000;
    std::nth_element(sorted.begin(), sorted.begin() + (ptrdiff_t)at, sorted.end());
    const double top = std::max(1e-6, sorted[at]);
    for(int z = 0; z < ZONES; z++) for(int y = 0; y < GH; y++) for(int x = 0; x < GW; x++)
        gimg.scanLine(z / 4 * GH + y)[z % 4 * GW + x] = (uint8_t)ToByte(std::sqrt(std::min(1.0, half[((size_t)z * GH + y) * GW + x] / top)));
    gimg.setText("scale", QString::number(top, 'g', 6));
    gimg.save(out + "/glow.png");
    std::fprintf(stderr, "%s: %d x %d, %d samples, %zu shapes, %zu lights\n", argv[2], W, HH, SPP, shapes.size(), lights.size());
    return 0;
}
