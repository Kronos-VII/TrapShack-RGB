/*---------------------------------------------------------*\
| relight.cpp                                               |
|                                                           |
|   Turns finished pictures of parts lit in red (pictures/) |
|   into the layers the app lights itself: the part without |
|   its light in grey, and how much light is in each pixel, |
|   from which of its lights, and from where along it       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <QGuiApplication>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    /* Where a light is in the picture: a ring (its middle and radii) or a line (its ends) */
    struct Lamp
    {
        int     light;
        bool    ring;
        QPointF a, b;
    };

    /* A piece cut out of the picture and turned: its outline, the place it turns round, where that goes
       (as parts of the layers' size), how far it turns and how large it becomes */
    struct Piece
    {
        QPolygonF outline;
        QPointF   round, to;
        double    turn, size;
    };

    struct Part
    {
        const char*          name;
        const char*          picture;
        int                  width;             /* of the layers                                      */
        QRectF               cut;               /* what is used of the picture; empty for all of it   */
        QPolygonF            onto;              /* the corners of it in a picture 1 wide, 1 high; empty for flat */
        double               aspect;            /* of the layers, with onto                           */
        QPolygonF            outline;           /* only what is inside it is used; empty for all      */
        std::vector<Piece>   under;             /* pieces behind it                                   */
        QPointF              behind;            /* a second frame behind it, this far off             */
        std::vector<Lamp>    lamps;
        QPolygonF            screen;            /* the corners of its screen                          */
        std::vector<QRectF>  hubs;              /* where the app draws the logo                       */
    };

    const Part PARTS[] =
    {
        { "fans", "fans", 1000, QRectF(45, 75, 1895, 635), QPolygonF({ { 0.085, 0.030 }, { 0.990, 0.095 }, { 0.990, 0.905 }, { 0.085, 0.985 } }), 2.42, {}, {}, QPointF(-0.068, 0.0),
          { { 0, true, { 397, 390 }, { 285, 285 } }, { 1, true, { 990, 390 }, { 285, 285 } }, { 2, true, { 1582, 390 }, { 285, 285 } } },
          {}, { QRectF(397 - 72, 390 - 72, 144, 144), QRectF(990 - 72, 390 - 72, 144, 144), QRectF(1582 - 72, 390 - 72, 144, 144) } },
        { "pump", "pump", 1400, QRectF(110, 55, 1530, 815), {}, 0, {}, {}, {},
          { { 0, false, { 145, 215 }, { 145, 720 } }, { 1, false, { 480, 815 }, { 1050, 815 } }, { 1, false, { 480, 220 }, { 1050, 220 } }, { 2, false, { 1120, 230 }, { 1620, 560 } } },
          QPolygonF({ { 468, 212 }, { 1030, 216 }, { 1030, 704 }, { 468, 704 } }), {} },
        /* The same cooler from the front: its bezel straightened, its hoses going up */
        { "cooler", "pump", 900, QRectF(365, 114, 753, 700), QPolygonF({ { 0.040, 0.062 }, { 0.655, 0.062 }, { 0.655, 0.945 }, { 0.040, 0.945 } }), 1.70,
          QPolygonF({ { 455, 114 }, { 1011, 114 }, { 1118, 228 }, { 1118, 705 }, { 1011, 814 }, { 455, 814 }, { 365, 705 }, { 365, 228 } }),
          { { QPolygonF({ { 1115, 280 }, { 1640, 260 }, { 1640, 640 }, { 1115, 760 } }), { 1130, 600 }, { 0.592, 0.640 }, -47.0, 0.80 } }, {},
          { { 1, false, { 480, 815 }, { 1050, 815 } }, { 0, false, { 365, 250 }, { 365, 700 } }, { 2, false, { 1118, 250 }, { 1118, 700 } } },
          QPolygonF({ { 468, 212 }, { 1030, 216 }, { 1030, 704 }, { 468, 704 } }), {} },
        { "panel", "panel", 1000, QRectF(48, 154, 2076, 420), QPolygonF({ { 0.012, 0.215 }, { 0.988, 0.075 }, { 0.988, 0.790 }, { 0.040, 0.960 } }), 2.42, {}, {}, {},
          { { 1, false, { 100, 560 }, { 2070, 560 } } }, QPolygonF({ { 80, 185 }, { 2092, 185 }, { 2092, 543 }, { 80, 543 } }), {} },
        { "pc", "pc", 1400, {}, {}, 0, {}, {}, {},
          { { 0, true, { 636, 220 }, { 230, 97 } }, { 1, true, { 1086, 197 }, { 208, 97 } }, { 2, true, { 1531, 156 }, { 222, 105 } },
            { 0, false, { 165, 230 }, { 130, 640 } }, { 2, false, { 1885, 60 }, { 1910, 800 } },
            { 1, false, { 1230, 800 }, { 1230, 350 } }, { 1, false, { 1345, 800 }, { 1345, 350 } }, { 1, true, { 948, 565 }, { 150, 150 } } },
          QPolygonF({ { 818, 432 }, { 1078, 432 }, { 1078, 698 }, { 818, 698 } }),
          { QRectF(636 - 38, 220 - 21, 76, 42), QRectF(1086 - 38, 197 - 21, 76, 42), QRectF(1531 - 38, 156 - 21, 76, 42) } },
        { "ram", "ram", 700, {}, {}, 0, {}, {}, {},
          { { 0, false, { 90, 180 }, { 1470, 20 } }, { 1, false, { 300, 330 }, { 1690, 150 } } }, {}, {} },
        { "board", "board", 700, QRectF(290, 0, 880, 1086), {}, 0, {}, {}, {},
          { { 0, false, { 320, 1000 }, { 480, 300 } }, { 1, false, { 500, 210 }, { 760, 230 } }, { 1, false, { 850, 640 }, { 520, 650 } }, { 2, false, { 960, 250 }, { 1040, 830 } } }, {}, {} },
    };

    double Linear(int byte)
    {
        const double s = byte / 255.0;
        return(s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4));
    }

    int Byte(double linear)
    {
        linear = std::clamp(linear, 0.0, 1.0);
        return((int)std::lround(255.0 * (linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055)));
    }

    /* How far a place is from a lamp, and where along the lamp it is nearest */
    double Away(const Lamp& lamp, QPointF p, double& along)
    {
        if(lamp.ring)
        {
            const double x = (p.x() - lamp.a.x()) / lamp.b.x(), y = (p.y() - lamp.a.y()) / lamp.b.y();
            const double turn = std::atan2(-y, x) / 6.283185307179586;
            along = turn < 0.0 ? turn + 1.0 : turn;
            return(std::max(0.0, std::hypot(x, y) - 1.0) * std::min(lamp.b.x(), lamp.b.y()));
        }
        const QPointF way = lamp.b - lamp.a, at = p - lamp.a;
        along = std::clamp(QPointF::dotProduct(at, way) / QPointF::dotProduct(way, way), 0.0, 1.0);
        const QPointF off = at - way * along;
        return(std::hypot(off.x(), off.y()));
    }

    bool Make(const Part& part, const QDir& from, const QDir& to)
    {
        QImage source(from.filePath(QString("%1.png").arg(part.picture)));
        if(source.isNull()) return(false);
        const QRectF cut   = part.cut.isEmpty() ? QRectF(source.rect()) : part.cut;
        const int    W     = part.width, H = (int)std::lround(part.onto.isEmpty() ? W * cut.height() / cut.width() : W / part.aspect);

        QTransform place;
        if(part.onto.isEmpty())
        {
            place.scale(W / cut.width(), H / cut.height());
            place.translate(-cut.x(), -cut.y());
        }
        else
        {
            QPolygonF corners;
            for(const QPointF& p : part.onto) corners << QPointF(p.x() * W, p.y() * H);
            if(!QTransform::quadToQuad(QPolygonF({ cut.topLeft(), cut.topRight(), cut.bottomRight(), cut.bottomLeft() }), corners, place)) return(false);
        }

        /* Drawn twice as large and brought down, so no edge breaks */
        const int BIG = 2;
        QImage    picture(W * BIG, H * BIG, QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        {
            QPainter p(&picture);
            p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
            if(!part.behind.isNull())
            {
                QImage dark = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
                QPainter shade(&dark);
                shade.setCompositionMode(QPainter::CompositionMode_SourceAtop);
                shade.fillRect(dark.rect(), QColor(0, 0, 0, 120));
                shade.end();
                p.setTransform(place * QTransform::fromTranslate(part.behind.x() * W, part.behind.y() * H) * QTransform::fromScale(BIG, BIG));
                p.drawImage(cut, dark, cut);
            }
            const auto draw = [&](const QTransform& where, const QPolygonF& outline)
            {
                p.setTransform(where * QTransform::fromScale(BIG, BIG));
                if(outline.isEmpty()) { p.drawImage(cut, source, cut); return; }
                QPainterPath shape;
                shape.addPolygon(outline);
                shape.closeSubpath();
                p.fillPath(shape, QBrush(source));
            };
            for(const Piece& piece : part.under)
            {
                QTransform turned;
                turned.translate(piece.to.x() * W, piece.to.y() * H);
                turned.rotate(piece.turn);
                turned.scale(piece.size, piece.size);
                turned.translate(-piece.round.x(), -piece.round.y());
                draw(turned, piece.outline);
            }
            draw(place, part.outline);
        }
        picture = picture.scaled(W, H, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);

        const QTransform back = place.inverted();
        QImage base(W, H, QImage::Format_ARGB32), light_map(W, H, QImage::Format_RGB888), glow(4, 3, QImage::Format_Grayscale8);
        glow.fill(0);
        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                const QRgb   c    = picture.pixel(x, y);
                const double r    = Linear(qRed(c)), g = Linear(qGreen(c)), b = Linear(qBlue(c));
                /* Red over grey is light; gold, whose green is over its blue, is not */
                const double lit  = std::max(0.0, r - std::max(g, b) - 4.0 * std::max(0.0, g - b));
                const double grey = lit > 0.0 ? std::max(g, b) : 0.3 * r + 0.6 * g + 0.1 * b;
                const int    v    = Byte(grey);
                base.setPixel(x, y, qRgba(v, v, v, qAlpha(c)));

                const QPointF at   = back.map(QPointF(x + 0.5, y + 0.5));
                double        best = 1e9, along = 0.0;
                int           light = 0;
                for(const Lamp& lamp : part.lamps)
                {
                    double       here = 0.0;
                    const double away = Away(lamp, at, here);
                    if(away < best) { best = away; along = here; light = lamp.light; }
                }
                uchar* e = light_map.scanLine(y) + x * 3;
                e[0] = (uchar)light;
                e[1] = (uchar)std::min(255, (int)(along * 256.0));
                e[2] = (uchar)std::lround(255.0 * std::sqrt(std::min(1.0, lit)));
            }
        }

        const auto seen = [&](QPointF p) { p = place.map(p); return(QString("%1 %2 ").arg(p.x() / W, 0, 'f', 5).arg(p.y() / H, 0, 'f', 5)); };
        QString screen, hubs;
        for(const QPointF& p : part.screen) screen += seen(p);
        for(const QRectF& h : part.hubs) hubs += seen(h.center()) + seen({ h.right(), h.center().y() }) + seen({ h.center().x(), h.top() });
        if(!screen.isEmpty()) base.setText("screen", screen.trimmed());
        if(!hubs.isEmpty())   base.setText("hubs", hubs.trimmed());
        light_map.setText("squared", "1");
        glow.setText("scale", "0");
        to.mkpath(part.name);
        const QDir out(to.filePath(part.name));
        std::printf("%s: %d x %d\n", part.name, W, H);
        return(base.save(out.filePath("base.png")) && light_map.save(out.filePath("emit.png")) && glow.save(out.filePath("glow.png")));
    }
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    if(argc != 3)
    {
        std::fprintf(stderr, "usage: relight <pictures folder> <out folder>\n");
        return(1);
    }
    for(const Part& part : PARTS)
    {
        if(!Make(part, QDir(argv[1]), QDir(argv[2]))) { std::fprintf(stderr, "%s failed\n", part.name); return(1); }
    }
    return(0);
}
