/*---------------------------------------------------------*\
| pcrender.cpp                                              |
|                                                           |
|   Renders the Home page PC once, offline, with a small    |
|   path tracer, into the pictures the app adds up live:    |
|                                                           |
|     base.png     the PC with every light off, lit only    |
|                  by a soft studio light                   |
|     glow_N.png   the light one zone throws onto the PC,   |
|                  the desk and the glass (eight zones),    |
|                  for a white light of unit strength       |
|     emit.png     which light each pixel shows directly:   |
|                  red = device, green = place along it,    |
|                  blue = how much of it shows              |
|                                                           |
|   Light adds up, so base + sum(colour x glow) + the lit   |
|   parts is the PC as it would look in those colours.      |
|   Every material is grey, so each picture is grey too.    |
|                                                           |
|   Build and run with pcrender/build.cmd                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPcCompose.h"

#include <QGuiApplication>
#include <QImage>
#include <QString>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
    | The case, in the same units and camera the app's old  |
    | drawing used: 1.12 long, 1.0 tall, 0.66 deep, glass   |
    | on the side (z = 0) and the front (x = L)             |
    \*-----------------------------------------------------*/
    const double L = 1.12, H = 1.0, D = 0.66, Y0 = 0.035, Y1 = H;

    /*-----------------------------------------------------*\
    | Materials: all grey, so light keeps its colour        |
    \*-----------------------------------------------------*/
    struct Material
    {
        double albedo;      /* diffuse reflectance                 */
        double f0;          /* reflectance straight on             */
        double rough;       /* 0 mirror .. 1 matte                 */
    };
    enum Mat
    {
        FRAME, PANEL, PCB, HEATSINK, FAN_PLASTIC, SHROUD, BACKPLATE, SPREADER,
        PUMP, SCREEN, DIFFUSER, SLEEVE, TUBE, FINS, TRAY, MAT_COUNT
    };
    const Material MATS[MAT_COUNT] =
    {
        { 0.045, 0.08, 0.28 },  /* FRAME: black anodised aluminium     */
        { 0.022, 0.04, 0.65 },  /* PANEL: black steel mesh             */
        { 0.030, 0.04, 0.55 },  /* PCB                                 */
        { 0.090, 0.30, 0.28 },  /* HEATSINK: dark gunmetal             */
        { 0.030, 0.04, 0.40 },  /* FAN_PLASTIC                         */
        { 0.070, 0.25, 0.25 },  /* SHROUD: graphite metal              */
        { 0.040, 0.20, 0.32 },  /* BACKPLATE                           */
        { 0.080, 0.35, 0.22 },  /* SPREADER: RAM heat spreader         */
        { 0.050, 0.10, 0.25 },  /* PUMP body                           */
        { 0.008, 0.05, 0.04 },  /* SCREEN: glossy black                */
        { 0.600, 0.04, 0.90 },  /* DIFFUSER: frosted plastic           */
        { 0.028, 0.03, 0.85 },  /* SLEEVE: braided cable               */
        { 0.030, 0.05, 0.45 },  /* TUBE: AIO hose                      */
        { 0.070, 0.25, 0.40 },  /* FINS: radiator                      */
        { 0.060, 0.04, 0.80 },  /* TRAY: the matte back wall           */
    };

    /*-----------------------------------------------------*\
    | Lights. Each is a tube: a ring or a straight line.    |
    | Every one belongs to a device (the same numbers the   |
    | app's effects use) and each device to a zone          |
    \*-----------------------------------------------------*/
    using TrapShackPcCompose::ZONES;
    using TrapShackPcCompose::ZoneOf;

    struct Light
    {
        int    dev;
        bool   ring;
        V      c, u, v, n;      /* ring: centre and its plane          */
        double R;               /* ring radius                         */
        V      a, b;            /* line ends                           */
        double r;               /* tube radius                         */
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
    enum Kind { BOX, FANFRAME, TORUS, CAPSULE, CYLINDER, RADIATOR };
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

    double Distance(const Shape& s, V p)
    {
        switch(s.kind)
        {
        case BOX:
            return RoundBox(Local(s, p), s.half, s.r);
        case RADIATOR:
        {
            V q = Local(s, p);
            double d = RoundBox(q, s.half, s.r);
            /* Fins: fine grooves across the underside */
            double g = 0.0016 * std::sin(q.x * TAU / 0.009);
            return d + (q.y < -s.half.y + 0.01 ? g : 0.0);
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
            return Len(pa - ba * h) - s.r;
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
            s.lo = { std::min(s.a.x, s.b.x) - s.r, std::min(s.a.y, s.b.y) - s.r, std::min(s.a.z, s.b.z) - s.r };
            s.hi = { std::max(s.a.x, s.b.x) + s.r, std::max(s.a.y, s.b.y) + s.r, std::max(s.a.z, s.b.z) + s.r };
            return;
        }
        V ext = s.half;
        if(s.kind == TORUS)    ext = { s.R + s.r, s.R + s.r, s.r };
        if(s.kind == CYLINDER) ext = { s.R + s.r, s.R + s.r, s.half.z + s.r };
        V e = Abs(s.u) * ext.x + Abs(s.v) * ext.y + Abs(s.n) * ext.z;
        e = e + V{ 0.004, 0.004, 0.004 };
        s.lo = s.c - e;
        s.hi = s.c + e;
    }

    void Box(V lo, V hi, int mat, double r = 0.002)
    {
        Shape s{};
        s.kind = BOX; s.mat = mat; s.r = r;
        s.c = (lo + hi) * 0.5; s.half = (hi - lo) * 0.5;
        s.u = { 1, 0, 0 }; s.v = { 0, 1, 0 }; s.n = { 0, 0, 1 };
        Bound(s); shapes.push_back(s);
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

    /*-----------------------------------------------------*\
    | Fans spin while the picture is taken, so their blades |
    | are a soft blur: a disc that some light passes        |
    \*-----------------------------------------------------*/
    struct Blades { V c, n; double r0, r1; };
    std::vector<Blades> blades;
    const double BLADE_COVER = 0.55;

    void Fan(V c, V u, V v, int dev)
    {
        const double R = 0.13, T = 0.050;
        V n = Cross(u, v);
        Shape f{};
        f.kind = FANFRAME; f.mat = FAN_PLASTIC; f.c = c; f.u = u; f.v = v; f.n = n;
        f.half = { R, R, T / 2 }; f.r = 0.022; f.R = R * 0.94;
        Bound(f); shapes.push_back(f);

        /* Rings of light on both faces of the bore, and round the hub */
        RingLight(dev, c + n * (T * 0.36),  u, v, R * 0.945, 0.0055);
        RingLight(dev, c - n * (T * 0.36),  u, v, R * 0.945, 0.0055);
        RingLight(dev, c - n * (T * 0.12),  u, v, R * 0.30, 0.0045);

        /* The hub */
        Shape h{};
        h.kind = CYLINDER; h.mat = FAN_PLASTIC; h.c = c + n * (T * 0.05); h.u = u; h.v = v; h.n = n;
        h.R = R * 0.27; h.half = { 0, 0, T * 0.22 }; h.r = 0.003;
        Bound(h); shapes.push_back(h);

        blades.push_back({ c, n, R * 0.31, R * 0.92 });
    }

    /*-----------------------------------------------------*\
    | The PC                                                |
    \*-----------------------------------------------------*/
    V   pump_centre;
    double pump_radius = 0;

    void Build()
    {
        const V X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };

        /* Shell: floor, roof, back wall, rear wall */
        Box({ 0.00, Y0 - 0.022, 0.00 }, { L, Y0, D + 0.02 }, PANEL, 0.004);
        Box({ 0.00, Y1, 0.00 }, { L, Y1 + 0.022, D + 0.02 }, PANEL, 0.004);
        Box({ 0.00, Y0, D }, { L, Y1, D + 0.02 }, TRAY, 0.002);
        Box({ -0.02, Y0, 0.00 }, { 0.00, Y1, D + 0.02 }, PANEL, 0.002);

        /* Frame rails; the glass corner at the front has no pillar */
        const double t = 0.016;
        Box({ -0.02, Y1 - t, -0.004 }, { L + 0.004, Y1 + 0.022, t - 0.004 }, FRAME, 0.006);
        Box({ -0.02, Y0 - 0.022, -0.004 }, { L + 0.004, Y0 + t, t - 0.004 }, FRAME, 0.006);
        Box({ L - t + 0.004, Y1 - t, -0.004 }, { L + 0.004, Y1 + 0.022, D + 0.02 }, FRAME, 0.006);
        Box({ L - t + 0.004, Y0 - 0.022, -0.004 }, { L + 0.004, Y0 + t, D + 0.02 }, FRAME, 0.006);
        Box({ -0.02, Y0 - 0.022, -0.004 }, { t - 0.02, Y1 + 0.022, t - 0.004 }, FRAME, 0.006);
        Box({ L - t + 0.004, Y0 - 0.022, D + 0.004 }, { L + 0.004, Y1 + 0.022, D + 0.02 }, FRAME, 0.006);

        /* Feet */
        const double fx[2] = { 0.05, L - 0.13 }, fz[2] = { 0.04, D - 0.06 };
        for(double x : fx) for(double z : fz) Box({ x, 0.0, z }, { x + 0.08, Y0 - 0.022, z + 0.04 }, FRAME, 0.004);

        /* Motherboard and what is on it */
        const double mz = D - 0.004;
        Box({ 0.14, 0.30, mz - 0.008 }, { 0.66, 0.88, mz }, PCB, 0.001);
        Box({ 0.16, 0.70, mz - 0.042 }, { 0.235, 0.86, mz - 0.008 }, HEATSINK, 0.004);
        Box({ 0.245, 0.80, mz - 0.036 }, { 0.43, 0.865, mz - 0.008 }, HEATSINK, 0.004);
        Box({ 0.50, 0.32, mz - 0.020 }, { 0.63, 0.40, mz - 0.008 }, HEATSINK, 0.004);
        Box({ 0.22, 0.50, mz - 0.016 }, { 0.45, 0.525, mz - 0.008 }, HEATSINK, 0.003);
        Box({ 0.14, 0.62, mz - 0.060 }, { 0.165, 0.87, mz - 0.008 }, SHROUD, 0.004);

        /* Memory: two sticks with a light bar along the top edge */
        for(int i = 0; i < 2; i++)
        {
            double x = 0.50 + i * 0.045;
            Box({ x, 0.56, D - 0.050 }, { x + 0.020, 0.80, mz - 0.008 }, SPREADER, 0.003);
            LineLight(50 + i, { x + 0.010, 0.565, D - 0.054 }, { x + 0.010, 0.795, D - 0.054 }, 0.0055);
        }

        /* AIO pump with its screen, and a light ring round the screen */
        pump_centre = { 0.32, 0.64, D - 0.112 };
        pump_radius = 0.066;
        {
            Shape p{};
            p.kind = CYLINDER; p.mat = PUMP; p.c = { 0.32, 0.64, (D - 0.110 + mz - 0.008) / 2 }; p.u = X; p.v = Y; p.n = Z;
            p.R = 0.076; p.half = { 0, 0, (mz - 0.008 - (D - 0.110)) / 2 }; p.r = 0.006;
            Bound(p); shapes.push_back(p);
            Shape sc{};
            sc.kind = CYLINDER; sc.mat = SCREEN; sc.c = { 0.32, 0.64, D - 0.111 }; sc.u = X; sc.v = Y; sc.n = Z;
            sc.R = 0.062; sc.half = { 0, 0, 0.002 }; sc.r = 0.001;
            Bound(sc); shapes.push_back(sc);
            RingLight(2, { 0.32, 0.64, D - 0.114 }, X, Y, 0.069, 0.0045);
        }

        /* Hoses from the pump to the radiator, two quadratic curves */
        for(int k = 0; k < 2; k++)
        {
            V a{ 0.36 + k * 0.025, 0.70 - k * 0.01, D - 0.095 };
            V m{ 0.78 + k * 0.02, 0.66, 0.24 };
            V b{ 0.93 + k * 0.025, Y1 - 0.12, 0.26 + k * 0.05 };
            V prev = a;
            for(int i = 1; i <= 18; i++)
            {
                double s = i / 18.0;
                V q = a * ((1 - s) * (1 - s)) + m * (2 * s * (1 - s)) + b * (s * s);
                Capsule(prev, q, 0.012, TUBE);
                prev = q;
            }
        }

        /* Graphics card: shroud, backplate, a light bar along its side */
        {
            const double x0 = 0.12, x1 = 0.70, y0 = 0.36, y1 = 0.45, z0 = 0.30, z1 = D - 0.03;
            Box({ x0, y0, z0 }, { x1, y1 - 0.008, z1 }, SHROUD, 0.010);
            Box({ x0 + 0.004, y1 - 0.008, z0 + 0.004 }, { x1 - 0.004, y1, z1 - 0.004 }, BACKPLATE, 0.003);
            LineLight(4, { x0 + 0.03, y1 - 0.024, z0 - 0.001 }, { x1 - 0.03, y1 - 0.024, z0 - 0.001 }, 0.004);
            /* Power cable up and back */
            Capsule({ 0.56, y1, z0 + 0.10 }, { 0.56, 0.50, z0 + 0.12 }, 0.008, SLEEVE);
            Capsule({ 0.56, 0.50, z0 + 0.12 }, { 0.60, 0.53, D - 0.02 }, 0.008, SLEEVE);
            Capsule({ 0.585, y1, z0 + 0.10 }, { 0.585, 0.50, z0 + 0.12 }, 0.008, SLEEVE);
            Capsule({ 0.585, 0.50, z0 + 0.12 }, { 0.625, 0.53, D - 0.02 }, 0.008, SLEEVE);
        }

        /* Main power cable into the board */
        for(int i = 0; i < 4; i++)
        {
            double y = 0.60 + i * 0.018;
            Capsule({ 0.67, y, D - 0.03 }, { 0.70, y, D - 0.05 }, 0.008, SLEEVE);
            Capsule({ 0.70, y, D - 0.05 }, { 0.74, y + 0.01, D - 0.005 }, 0.008, SLEEVE);
        }

        /* Radiator under the top fans */
        {
            Shape r{};
            r.kind = RADIATOR; r.mat = FINS; r.u = X; r.v = Y; r.n = Z;
            r.c = { 0.48, Y1 - 0.064 - 0.016, 0.33 }; r.half = { 0.42, 0.016, 0.135 }; r.r = 0.003;
            Bound(r); shapes.push_back(r);
        }

        /* Ten fans: three on the floor, three on top, three in the front, one at the rear */
        const double fanx[3] = { 0.20, 0.48, 0.76 };
        for(int i = 0; i < 3; i++) Fan({ fanx[i], Y0 + 0.027, 0.33 }, X, Z * -1.0, 10 + i);
        for(int i = 0; i < 3; i++) Fan({ fanx[i], Y1 - 0.027 - 0.010, 0.33 }, X, Z, 20 + i);
        const double fany[3] = { 0.22, 0.50, 0.78 };
        for(int i = 0; i < 3; i++) Fan({ L - 0.042, fany[i], 0.34 }, Z * -1.0, Y, 30 + i);
        Fan({ 0.027, 0.66, 0.33 }, Z, Y, 40);

        /* Light strips just inside the top and bottom edges of the glass */
        LineLight(5, { 0.03, Y1 - 0.020, 0.012 }, { L - 0.03, Y1 - 0.020, 0.012 }, 0.003);
        LineLight(6, { L - 0.012, Y1 - 0.020, 0.03 }, { L - 0.012, Y1 - 0.020, D - 0.03 }, 0.003);
        LineLight(7, { 0.03, Y0 + 0.020, 0.012 }, { L - 0.03, Y0 + 0.020, 0.012 }, 0.003);
        LineLight(8, { L - 0.012, Y0 + 0.020, 0.03 }, { L - 0.012, Y0 + 0.020, D - 0.03 }, 0.003);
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

    /* The two glass panels: the side (z = 0) and the front (x = L) */
    bool Glass(V o, V d, double tmax, double& t, V& n)
    {
        t = tmax;
        bool hit = false;
        if(std::fabs(d.z) > 1e-9)
        {
            double s = (0.0 - o.z) / d.z;
            V p = o + d * s;
            if(s > 1e-5 && s < t && p.x >= 0 && p.x <= L && p.y >= Y0 && p.y <= Y1) { t = s; n = { 0, 0, -1 }; hit = true; }
        }
        if(std::fabs(d.x) > 1e-9)
        {
            double s = (L - o.x) / d.x;
            V p = o + d * s;
            if(s > 1e-5 && s < t && p.z >= 0 && p.z <= D && p.y >= Y0 && p.y <= Y1) { t = s; n = { 1, 0, 0 }; hit = true; }
        }
        return hit;
    }

    bool Blade(V o, V d, double tmax, double& t, V& n, Rng& rng)
    {
        t = tmax;
        bool hit = false;
        for(const Blades& b : blades)
        {
            double dn = Dot(d, b.n);
            if(std::fabs(dn) < 1e-9) continue;
            double s = Dot(b.c - o, b.n) / dn;
            if(s < 1e-5 || s >= t) continue;
            double r = Len(o + d * s - b.c);
            if(r < b.r0 || r > b.r1) continue;
            /* Blades are wider at the tips, and catch a little less near the hub */
            double cover = BLADE_COVER * (0.75 + 0.25 * (r - b.r0) / (b.r1 - b.r0));
            if(rng() > cover) continue;
            t = s; n = b.n; hit = true;
        }
        return hit;
    }

    /* The desk under the PC fades into the page */
    const V DESK_CENTRE{ L / 2, 0, D / 2 };
    double DeskFade(V p)
    {
        double r = Len(V{ p.x - DESK_CENTRE.x, 0, p.z - DESK_CENTRE.z });
        return std::clamp((0.95 - r) / 0.45, 0.0, 1.0);
    }

    /*-----------------------------------------------------*\
    | Studio light: a big soft key light above and in front,|
    | a rim light behind, and a little fill everywhere      |
    \*-----------------------------------------------------*/
    struct Softbox { V dir; double cos_max; double radiance; };
    const Softbox SOFTBOXES[3] =
    {
        { Unit(V{ 0.55, 0.85, -0.45 }), std::cos(0.42), 4.5 },
        { Unit(V{ -0.75, 0.45, 0.55 }), std::cos(0.30), 2.5 },
        { Unit(V{ -0.50, 0.30, -0.83 }), std::cos(0.30), 0.7 },   /* a soft sheen on the side glass */
    };
    double Ambient(V d)  { return 0.010 + 0.012 * std::max(0.0, d.y); }
    const double BACKGROUND = 0.00182;  /* #060606, the app's page colour, linear */

    double Sky(V d, bool boxes)
    {
        double l = Ambient(d);
        if(boxes) for(const Softbox& s : SOFTBOXES) if(Dot(d, s.dir) > s.cos_max) l += s.radiance;
        return l;
    }

    /*-----------------------------------------------------*\
    | Light from the zone tubes                             |
    \*-----------------------------------------------------*/
    const double EMISSION = 5.0;
    const double FIREFLY  = 1.5;      /* the most one sample adds: keeps the grain down */

    double Transmission(V o, V d, double dist)
    {
        double k = 1.0, t;
        V n;
        if(Glass(o, d, dist, t, n)) k *= 0.92;
        for(const Blades& b : blades)
        {
            double dn = Dot(d, b.n);
            if(std::fabs(dn) < 1e-9) continue;
            double s = Dot(b.c - o, b.n) / dn;
            if(s < 1e-5 || s >= dist) continue;
            double r = Len(o + d * s - b.c);
            if(r >= b.r0 && r <= b.r1) k *= 1.0 - BLADE_COVER * 0.5;
        }
        return k;
    }

    bool Visible(V o, V d, double dist)
    {
        double t;
        int w;
        if(March(o, d, dist, t, w)) return false;
        /* The desk */
        if(d.y < 0 && o.y > 0 && -o.y / d.y < dist) return false;
        return true;
    }

    struct ZoneLights { std::vector<int> index; std::vector<double> cdf; double total = 0; };
    ZoneLights zone_lights[ZONES];

    void PrepareLights()
    {
        for(size_t i = 0; i < lights.size(); i++)
        {
            ZoneLights& z = zone_lights[ZoneOf(lights[i].dev)];
            z.total += lights[i].Length();
            z.index.push_back((int)i);
            z.cdf.push_back(z.total);
        }
    }

    /* One sample of the light a zone throws at a point (diffuse, albedo 1) */
    double ZoneLight(int zone, V x, V n, Rng& rng)
    {
        const ZoneLights& z = zone_lights[zone];
        if(z.total <= 0) return 0;
        double pick = rng() * z.total;
        size_t k = std::lower_bound(z.cdf.begin(), z.cdf.end(), pick) - z.cdf.begin();
        const Light& l = lights[z.index[std::min(k, z.index.size() - 1)]];
        V p, tangent;
        l.Sample(rng(), p, tangent);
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
        return EMISSION * (2 * l.r) * sin_a * cos_x / d2 * z.total / PI * Transmission(x + n * 0.0008, dir, reach);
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
            sum += s.radiance * cos_x / PI / pdf * Transmission(x + n * 0.0008, dir, 4.0);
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
        bool   primary = true;      /* only glass on the way so far      */
        bool   diffuse = false;     /* the last bounce was diffuse       */
        bool   off_desk = false;    /* the last bounce was off the desk  */

        for(int bounce = 0; bounce < 7; bounce++)
        {
            /* The nearest of: the solid parts, the glass, a fan's blades, the desk */
            enum { NOTHING, SOLID, GLASS, BLADE, DESK } kind = NOTHING;
            double nearest = 6.0, t;
            int    which = -1;
            V      n_glass, n_blade;
            if(March(o, d, 6.0, t, which)) { nearest = t; kind = SOLID; }
            if(Glass(o, d, nearest, t, n_glass)) { nearest = t; kind = GLASS; }
            if(Blade(o, d, nearest, t, n_blade, rng)) { nearest = t; kind = BLADE; }
            if(d.y < 0 && o.y > 0 && -o.y / d.y < nearest) { nearest = -o.y / d.y; kind = DESK; }

            if(kind == NOTHING)
            {
                /* The desk shows the PC, not the studio's lights */
                out.base += thr * (primary ? BACKGROUND : Sky(d, !diffuse && !off_desk));
                break;
            }

            if(kind == GLASS)
            {
                V p = o + d * nearest;
                double c = std::fabs(Dot(d, n_glass));
                double f = 0.04 + 0.96 * std::pow(1 - c, 5);
                f = std::min(1.0, f * 1.8);                 /* two faces */
                if(rng() < f) d = Reflect(d, n_glass);
                else thr *= 0.94;
                o = p + d * 0.0005;
                continue;
            }

            V p, n;
            const Material* m = nullptr;
            Material desk{ 0.0, 0.05, 0.10 };
            Material blade{ 0.55, 0.04, 1.0 };
            int light = -1;

            p = o + d * nearest;
            if(kind == DESK)
            {
                n = { 0, 1, 0 };
                double fade = DeskFade(p);
                if(primary) out.base += thr * (1 - fade) * BACKGROUND;
                thr *= fade;
                if(thr < 1e-4) break;
                m = &desk;
            }
            else if(kind == BLADE)
            {
                n = Dot(n_blade, d) > 0 ? -n_blade : n_blade;
                m = &blade;
            }
            else
            {
                n = Normal(p);
                if(Dot(n, d) > 0) n = -n;
                const Shape& s = shapes[which];
                if(s.mat < 0)
                {
                    light = -s.mat - 1;
                    m = &MATS[DIFFUSER];
                }
                else m = &MATS[s.mat];
            }

            /* A light seen straight on keeps its own colour, light by
               light, so it stays out of the zone's averaged glow. Seen
               through glass or in a reflection it joins that glow */
            if(light >= 0)
            {
                const Light& l = lights[light];
                if(!diffuse && !primary) out.glow[ZoneOf(l.dev)] += std::min(FIREFLY, thr * EMISSION);
                if(primary)
                {
                    out.dev  = l.dev;
                    out.u    = l.U(p);
                    out.seen = thr;
                }
            }
            primary = false;

            /* Blades let half the light through to the other side */
            if(kind == BLADE && rng() < 0.5)
            {
                n = -n;
            }

            double c = std::max(0.0, Dot(-d, n));
            double f = m->f0 + (1 - m->f0) * std::pow(1 - c, 5);
            if(rng() < f)
            {
                V r = Reflect(d, n);
                r = Unit(r + InSphere(rng) * (m->rough * m->rough));
                if(Dot(r, n) <= 0) break;
                d = r;
                diffuse = false;
                off_desk = kind == DESK;
            }
            else
            {
                thr *= m->albedo;
                if(thr < 1e-5) break;
                V x = p + n * 0.0006;
                out.base += thr * SoftboxLight(x, n, rng);
                for(int z = 0; z < ZONES; z++) out.glow[z] += std::min(FIREFLY, thr * ZoneLight(z, x, n, rng));
                d = CosineDir(n, rng);
                diffuse = true;
                off_desk = false;
            }
            o = p + n * 0.0008;

            if(bounce >= 3)
            {
                double keep = std::min(0.9, thr * 4);
                if(rng() > keep) break;
                thr /= keep;
            }
        }
        return out;
    }

    /*-----------------------------------------------------*\
    | Camera: the old drawing's, so the PC sits where it    |
    | always did                                            |
    \*-----------------------------------------------------*/
    const V CAM{ 1.60, 0.64, -1.40 }, TARGET{ 0.60, 0.46, 0.33 };
    const double FOCAL = 2.42;

    int ToByte(double v) { return std::clamp((int)std::lround(v * 255.0), 0, 255); }
    double Srgb(double l) { l = std::max(0.0, l); return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1 / 2.4) - 0.055; }
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    if(argc < 2)
    {
        std::fprintf(stderr, "usage: pcrender <out folder> [width] [samples]\n");
        return 2;
    }
    const QString out = QString::fromLocal8Bit(argv[1]);
    const int W   = argc > 2 ? std::atoi(argv[2]) : 1200;
    const int HH  = W * 3 / 4;
    const int SPP = argc > 3 ? std::atoi(argv[3]) : 96;

    Build();
    PrepareLights();

    const V fw = Unit(TARGET - CAM), rt = Unit(Cross(fw, V{ 0, 1, 0 })), up = Cross(rt, fw);
    const double S = HH, ox = (W - S) / 2, oy = 0;

    std::vector<double> base((size_t)W * HH), glow((size_t)W * HH * ZONES);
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
                double b = 0, g[ZONES] = {};
                double vote[64] = {}, uc[64] = {}, us[64] = {};
                for(int s = 0; s < SPP; s++)
                {
                    double sx = x + rng(), sy = y + rng();
                    double a = (S * 0.5 - (sx - ox)) / (S * 0.5) / FOCAL;
                    double c = (S * 0.5 - (sy - oy)) / (S * 0.5) / FOCAL;
                    V d = Unit(fw + rt * a + up * c);
                    Sample smp = Trace(CAM, d, rng);
                    b += smp.base;
                    for(int z = 0; z < ZONES; z++) g[z] += smp.glow[z];
                    if(smp.dev >= 0 && smp.dev < 64)
                    {
                        vote[smp.dev] += smp.seen;
                        uc[smp.dev]   += smp.seen * std::cos(smp.u * TAU);
                        us[smp.dev]   += smp.seen * std::sin(smp.u * TAU);
                    }
                }
                size_t i = (size_t)y * W + x;
                base[i] = b / SPP;
                for(int z = 0; z < ZONES; z++) glow[i * ZONES + z] = g[z] / SPP;
                int dev = (int)(std::max_element(vote, vote + 64) - vote);
                if(vote[dev] > 0)
                {
                    double ang = std::atan2(us[dev], uc[dev]);
                    if(ang < 0) ang += TAU;
                    direct[i * 3 + 0] = (uint8_t)dev;
                    direct[i * 3 + 1] = (uint8_t)std::min(255, (int)(ang / TAU * 256));
                    direct[i * 3 + 2] = (uint8_t)ToByte(vote[dev] / SPP);
                }
            }
            if(y % 50 == 0) std::fprintf(stderr, "row %d of %d\n", y, HH);
        }
    };
    std::vector<std::thread> pool;
    unsigned int threads = std::max(1u, std::thread::hardware_concurrency());
    for(unsigned int i = 0; i < threads; i++) pool.emplace_back(work);
    for(std::thread& th : pool) th.join();

    /*-----------------------------------------------------*\
    | Write the pictures                                    |
    \*-----------------------------------------------------*/
    QImage bimg(W, HH, QImage::Format_Grayscale8);
    for(int y = 0; y < HH; y++) for(int x = 0; x < W; x++) bimg.scanLine(y)[x] = (uint8_t)ToByte(Srgb(base[(size_t)y * W + x]));
    bimg.save(out + "/base.png");

    QImage eimg(W, HH, QImage::Format_RGB888);
    for(int y = 0; y < HH; y++) std::copy(&direct[(size_t)y * W * 3], &direct[(size_t)y * W * 3] + W * 3, eimg.scanLine(y));
    /* Where the pump's screen is, for the temperature the app writes on it */
    {
        V d = pump_centre - CAM;
        double zc = Dot(d, fw), s = FOCAL / zc * S * 0.5;
        eimg.setText("pump", QString("%1 %2 %3").arg(ox + S * 0.5 - Dot(d, rt) * s).arg(oy + S * 0.5 - Dot(d, up) * s).arg(pump_radius * s));
    }
    eimg.save(out + "/emit.png");

    /* Glow at half size: it is soft, and the four pixels average away the grain */
    const int GW = W / 2, GH = HH / 2;
    for(int z = 0; z < ZONES; z++)
    {
        std::vector<double> half((size_t)GW * GH);
        double top = 0;
        for(int y = 0; y < GH; y++) for(int x = 0; x < GW; x++)
        {
            double v = 0;
            for(int k = 0; k < 4; k++) v += glow[((size_t)(y * 2 + k / 2) * W + x * 2 + k % 2) * ZONES + z];
            half[(size_t)y * GW + x] = v / 4;
        }
        std::vector<double> sorted = half;
        std::nth_element(sorted.begin(), sorted.begin() + sorted.size() * 9995 / 10000, sorted.end());
        top = std::max(1e-6, sorted[sorted.size() * 9995 / 10000]);
        QImage gimg(GW, GH, QImage::Format_Grayscale8);
        for(int y = 0; y < GH; y++) for(int x = 0; x < GW; x++) gimg.scanLine(y)[x] = (uint8_t)ToByte(std::sqrt(std::min(1.0, half[(size_t)y * GW + x] / top)));
        gimg.setText("scale", QString::number(top, 'g', 6));
        gimg.save(out + QString("/glow_%1.png").arg(z));
    }
    std::fprintf(stderr, "done: %d x %d, %d samples, %zu shapes, %zu lights\n", W, HH, SPP, shapes.size(), lights.size());
    return 0;
}
