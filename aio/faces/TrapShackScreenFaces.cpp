/*---------------------------------------------------------*\
| TrapShackScreenFaces.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreenFaces.h"
#include "TrapShackHeat.h"
#include "TrapShackLogo.h"
#include "TrapShackWordmark.h"

#include <QCache>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QLocale>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace TrapShackScreenFaces
{

namespace
{
    const QColor    BACKGROUND(8, 8, 11);
    const QColor    TEXT(242, 242, 245);
    const QColor    TEXT2(156, 156, 168);
    const QColor    TRACK(255, 255, 255, 22);

    QString Display()
    {
        static QString family = []()
        {
            int id = QFontDatabase::addApplicationFont(":/qml/fonts/Outfit.ttf");
            QStringList families = (id >= 0) ? QFontDatabase::applicationFontFamilies(id) : QStringList();
            return(families.isEmpty() ? QString("Segoe UI") : families.first());
        }();
        return(family);
    }

    QString Body()
    {
        static QString family = []()
        {
            int id = QFontDatabase::addApplicationFont(":/qml/fonts/Inter.ttf");
            QStringList families = (id >= 0) ? QFontDatabase::applicationFontFamilies(id) : QStringList();
            return(families.isEmpty() ? QString("Segoe UI") : families.first());
        }();
        return(family);
    }

    QFont Font(const QString& family, double pixels, int weight)
    {
        QFont font(family);
        font.setPixelSize(qMax(6, (int)std::lround(pixels)));
        font.setWeight((QFont::Weight)weight);
        return(font);
    }

    /* A temperature is coloured by how warm it is, as in the app. One given a
       colour of its own (own) keeps that until it is warm */
    QColor TempColor(const char* kind, double celsius, const QColor& own)
    {
        const TrapShackHeat::Scale& scale = *TrapShackHeat::Of(kind);

        if(celsius < 0)                              return(own.isValid() ? own : TEXT2);
        if(own.isValid() && celsius < scale.warm)    return(own);

        const TrapShackHeat::Colour colour = TrapShackHeat::Paint(scale, celsius);
        return(QColor(colour.r, colour.g, colour.b));
    }

    QString Degrees(double celsius, const Values& v, bool tenths = false)
    {
        if(celsius < 0)
        {
            return(QString::fromUtf8("—"));
        }

        double shown = v.fahrenheit ? celsius * 9.0 / 5.0 + 32.0 : celsius;
        return(QString::number(shown, 'f', tenths ? 1 : 0) + QString::fromUtf8("°"));
    }

    QString Unit(const Values& v)
    {
        return(QString::fromUtf8(v.fahrenheit ? "°F" : "°C"));
    }

    QString Rpm(int rpm)
    {
        return(rpm < 0 ? QString::fromUtf8("—") : QLocale(QLocale::English).toString(rpm));
    }

    QString Percent(double load)
    {
        return(load < 0 ? QString::fromUtf8("—") : QString::number(qRound(load)) + "%");
    }

    void Text(QPainter& p, const QRectF& box, const QString& text, const QFont& font, const QColor& color, int flags = Qt::AlignCenter)
    {
        p.setFont(font);
        p.setPen(color);
        p.drawText(box, flags, text);
    }

    /* Strands of light sweeping in from both sides to meet low in the middle */
    void Waves(QPainter& p, const QSizeF& size, const QColor& accent)
    {
        const double w = size.width(), h = size.height();

        QLinearGradient floor(QPointF(0, h), QPointF(0, h * 0.25));
        QColor          red = accent;
        red.setAlphaF(0.30f);
        floor.setColorAt(0.0, red);
        red.setAlphaF(0.0f);
        floor.setColorAt(1.0, red);
        p.fillRect(QRectF(0, 0, w, h), floor);

        struct Pass { double width; double alpha; };
        for(int i = 0; i < 7; i++)
        {
            const double lift = 0.16 + i * 0.105, low = 0.97 - i * 0.022;
            QPainterPath strand(QPointF(-w * 0.02, h * lift));
            strand.cubicTo(w * 0.16, h * (lift + 0.18), w * (0.20 + i * 0.012), h * low, w * 0.5, h * low);
            strand.cubicTo(w * (0.80 - i * 0.012), h * low, w * 0.84, h * (0.95 - lift * 0.6), w * 1.02, h * (0.80 - lift * 0.85));

            const double own = i % 3 == 0 ? 1.0 : 0.45;
            for(const Pass& pass : { Pass { 0.060, 0.07 }, Pass { 0.022, 0.14 }, Pass { 0.005, 0.85 } })
            {
                QLinearGradient along(QPointF(0, 0), QPointF(w, 0));
                const std::pair<double, double> stops[] = { { 0.0, 0.15 }, { 0.26, 1.0 }, { 0.5, 0.35 }, { 0.74, 1.0 }, { 1.0, 0.15 } };
                for(const auto& stop : stops)
                {
                    QColor light = pass.width < 0.01 ? accent.lighter(118) : accent;
                    light.setAlphaF((float)(pass.alpha * own * stop.second));
                    along.setColorAt(stop.first, light);
                }
                p.strokePath(strand, QPen(along, qMax(1.0, h * pass.width), Qt::SolidLine, Qt::RoundCap));
            }
        }
    }

    /*-----------------------------------------------------*\
    | The angular backgrounds and the ribbon, drawn on a    |
    | sheet of 1600 x 400 stretched to the screen: the      |
    | shapes stretch, the lines and lights on them do not   |
    \*-----------------------------------------------------*/
    class Sheet
    {
    public:
        Sheet(QPainter& painter, const QSizeF& size, const QColor& accent) : p(painter), accent(accent),
            fit(QTransform::fromScale(size.width() / 1600.0, size.height() / 400.0)), unit(qMin(size.width(), size.height()) / 400.0) {}

        void Plate(const QPolygonF& shape)
        {
            const QRectF    box = fit.map(shape).boundingRect();
            QLinearGradient steel(box.topLeft(), box.bottomRight());
            steel.setColorAt(0.00, QColor(25, 25, 28));
            steel.setColorAt(0.42, QColor(43, 42, 44));
            steel.setColorAt(0.70, QColor(12, 12, 14));
            steel.setColorAt(1.00, QColor(5, 5, 6));
            p.setPen(Qt::NoPen);
            p.setBrush(steel);
            p.drawPolygon(fit.map(shape));
        }

        void Edge(const QPointF& a, const QPointF& b)
        {
            QLinearGradient light(fit.map(a), fit.map(b));
            light.setColorAt(0.0, QColor(149, 144, 149, 40));
            light.setColorAt(0.5, QColor(149, 144, 149, 190));
            light.setColorAt(1.0, QColor(149, 144, 149, 20));
            p.setPen(QPen(light, qMax(1.0, unit * 1.2)));
            p.drawLine(fit.map(a), fit.map(b));
        }

        void Beam(const QPainterPath& path, double strength = 1.0)
        {
            const struct { double width; double alpha; } passes[] = { { 40, 0.05 }, { 27, 0.08 }, { 17, 0.13 }, { 9, 0.26 }, { 4.2, 0.90 } };
            for(const auto& pass : passes)
            {
                p.strokePath(fit.map(path), QPen(Tint(accent, pass.alpha * strength), qMax(1.0, unit * pass.width * (0.4 + 0.6 * strength)), Qt::SolidLine, Qt::RoundCap));
            }
            p.strokePath(fit.map(path), QPen(Tint(Pale(), 0.85 * strength), qMax(0.7, unit * 1.4), Qt::SolidLine, Qt::RoundCap));
        }

        void Beam(const QPointF& a, const QPointF& b, double strength = 1.0)
        {
            QPainterPath line(a);
            line.lineTo(b);
            Beam(line, strength);
        }

        /* A pool of light, as wide and high as it is on the sheet's own scale */
        void Pool(const QPointF& at, double wide, double high, double strength = 1.0)
        {
            QRadialGradient light(QPointF(0, 0), 1.0);
            light.setColorAt(0.00, Tint(Pale(), 0.9 * strength));
            light.setColorAt(0.10, Tint(accent, 0.75 * strength));
            light.setColorAt(0.35, Tint(accent, 0.36 * strength));
            light.setColorAt(0.65, Tint(accent, 0.10 * strength));
            light.setColorAt(1.00, Tint(accent, 0.0));
            p.save();
            p.translate(fit.map(at));
            p.scale(unit * wide, unit * high);
            p.setPen(Qt::NoPen);
            p.setBrush(light);
            p.drawEllipse(QPointF(0, 0), 1.0, 1.0);
            p.restore();
        }

        void Shade(const QPainterPath& shape, double alpha)
        {
            p.fillPath(fit.map(shape), Tint(accent, alpha));
        }

    private:
        QPainter&           p;
        const QColor        accent;
        const QTransform    fit;
        const double        unit;

        static QColor Tint(QColor color, double alpha) { color.setAlphaF((float)qBound(0.0, alpha, 1.0)); return(color); }
        QColor        Pale() const                     { return(QColor((accent.red() + 255) / 2, (accent.green() + 255) / 2, (accent.blue() + 255) / 2)); }
    };

    void Ribbon(Sheet& sheet)
    {
        QPainterPath upper(QPointF(0, 337)), lower(QPointF(0, 365)), between(QPointF(0, 337));
        upper.cubicTo(400, 397, 650, 337, 980, 232);
        upper.cubicTo(1310, 127, 1400, 0, 1600, 0);
        lower.cubicTo(470, 405, 820, 330, 1130, 220);
        lower.cubicTo(1440, 110, 1450, 77, 1600, 90);
        between = upper;
        between.lineTo(1600, 90);
        between.connectPath(lower.toReversed());
        sheet.Shade(between, 0.15);
        sheet.Beam(upper);
        sheet.Beam(lower, 0.6);
        sheet.Pool(QPointF(1000, 225), 190, 34);
    }

    /* Two bands of silk that cross the corners and leave the middle free for the name */
    void Silk(Sheet& sheet)
    {
        for(int i = 0; i < 5; i++)
        {
            const double own = i == 0 ? 1.0 : 0.62 - i * 0.10;
            QPainterPath top(QPointF(-40, 92 - i * 15));
            top.cubicTo(260, 130 - i * 24, 640, 104 - i * 28, 1010 - i * 70, -20);
            QPainterPath foot(QPointF(150 + i * 60, 420));
            foot.cubicTo(620, 392 - i * 6, 1000, 384 - i * 12, 1240, 322 - i * 9);
            foot.cubicTo(1420, 276 - i * 7, 1520, 214 + i * 13, 1640, 196 + i * 26);
            sheet.Beam(top, own * 0.8);
            sheet.Beam(foot, own);
        }
        sheet.Pool(QPointF(1330, 300), 150, 46, 0.8);
        sheet.Pool(QPointF(420, 88), 130, 30, 0.6);
    }

    void DrawSheet(QPainter& p, const QSizeF& size, const QColor& accent, const QString& back)
    {
        Sheet sheet(p, size, accent);

        if(back == "silk")
        {
            Ribbon(sheet);
        }
        else if(back == "angular")
        {
            sheet.Plate({ { 0, 0 }, { 278, 0 }, { 678, 400 }, { 410, 400 } });
            sheet.Plate({ { 1600, 0 }, { 1293, 0 }, { 893, 400 }, { 1160, 400 } });
            sheet.Beam({ 210, 0 }, { 610, 400 });
            sheet.Beam({ 1390, 0 }, { 990, 400 });
            sheet.Pool({ 610, 400 }, 190, 46);
            sheet.Pool({ 990, 400 }, 190, 46);
        }
        else if(back == "diagonal")
        {
            sheet.Plate({ { 0, 400 }, { 400, 0 }, { 650, 0 }, { 250, 400 } });
            sheet.Plate({ { 600, 400 }, { 1000, 0 }, { 1250, 0 }, { 850, 400 } });
            sheet.Beam({ 210, 400 }, { 610, 0 });
            sheet.Beam({ 810, 400 }, { 1210, 0 }, 0.5);
            sheet.Pool({ 410, 200 }, 95, 92);
        }
        else if(back == "graphite")
        {
            sheet.Plate({ { 0, 400 }, { 400, 0 }, { 900, 0 }, { 500, 400 } });
            sheet.Plate({ { 700, 400 }, { 1100, 0 }, { 1600, 0 }, { 1200, 400 } });
            sheet.Edge({ 0, 400 }, { 400, 0 });
            sheet.Edge({ 500, 400 }, { 900, 0 });
            sheet.Edge({ 700, 400 }, { 1100, 0 });
            sheet.Edge({ 1200, 400 }, { 1600, 0 });
        }
        else if(back == "triptych")
        {
            for(const double x : { 1600.0 / 3, 3200.0 / 3 })
            {
                sheet.Plate({ { x - 60, 0 }, { x + 90, 0 }, { x + 6, 400 }, { x - 144, 400 } });
                sheet.Beam({ x + 64, 0 }, { x - 20, 400 }, 0.55);
                sheet.Beam({ x + 24, 0 }, { x - 60, 400 }, 0.25);
                sheet.Pool({ x + 24, 0 }, 80, 50, 0.45);
                sheet.Pool({ x - 40, 400 }, 130, 60, 0.8);
            }
            sheet.Pool({ 1600, 400 }, 200, 90, 0.8);
        }
        else if(back == "pillars")
        {
            /* Narrow enough to stand between three readings */
            for(const double x : { 1600.0 / 3, 3200.0 / 3 })
            {
                sheet.Plate({ { x + 12, 0 }, { x + 70, 0 }, { x - 12, 400 }, { x - 70, 400 } });
                sheet.Beam({ x + 12, 0 }, { x - 70, 400 }, 0.2);
                sheet.Beam({ x + 70, 0 }, { x - 12, 400 }, 0.55);
                sheet.Pool({ x - 41, 400 }, 110, 26, 0.8);
            }
        }
        else
        {
            Silk(sheet);
        }
    }

    /* What is behind a face or a layout */
    void DrawBackdrop(QPainter& p, const QRectF& area, const QColor& accent, const QString& back)
    {
        p.fillRect(area, back == "black" ? QColor(Qt::black) : BACKGROUND);

        if(back == "black")
        {
            return;
        }
        if(back == "colour")
        {
            QLinearGradient wash(area.topLeft(), area.bottomRight());
            wash.setColorAt(0.0, accent.darker(170));
            wash.setColorAt(1.0, accent.darker(520));
            p.fillRect(area, wash);
            return;
        }
        if(back != "glow")
        {
            const bool standing = area.height() > 2 * area.width(), bar = standing || area.width() > 2 * area.height();
            p.save();
            if(standing)                                /* along its length */
            {
                p.translate(area.width(), 0);
                p.rotate(90);
            }
            const QSizeF lying = standing ? area.size().transposed() : area.size();
            if(bar && back == "wave")   Waves(p, lying, accent);
            else                        DrawSheet(p, lying, accent, back);
            p.restore();
            return;
        }

        QRadialGradient glow(area.center().x(), area.top() - area.height() * 0.15, area.width() * 0.9);
        QColor          inner = accent;
        inner.setAlpha(60);
        glow.setColorAt(0.0, inner);
        glow.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(area, glow);
    }

    /* Only the readings on it change, so each one is drawn once and kept */
    void Backdrop(QPainter& p, const QSize& size, const QColor& accent, const QString& back)
    {
        static QMutex                  guard;
        static QCache<QString, QImage> kept(16 * 1024);      /* KB */

        const QString key = QString("%1 %2 %3 %4").arg(size.width()).arg(size.height()).arg(accent.name(), back);
        QMutexLocker  lock(&guard);
        if(const QImage* ready = kept.object(key))
        {
            p.drawImage(0, 0, *ready);
            return;
        }

        QImage image(size, QImage::Format_RGB32);
        {
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            DrawBackdrop(painter, QRectF(QPointF(0, 0), size), accent, back);
        }
        p.drawImage(0, 0, image);
        kept.insert(key, new QImage(image), qMax<qsizetype>(1, image.sizeInBytes() / 1024));
    }

    void Ring(QPainter& p, const QPointF& centre, double radius, double thickness, double share, const QColor& color)
    {
        QRectF box(centre.x() - radius, centre.y() - radius, radius * 2, radius * 2);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(TRACK, thickness, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(box, 225 * 16, -270 * 16);

        if(share > 0)
        {
            p.setPen(QPen(color, thickness, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(box, 225 * 16, -(int)std::lround(270.0 * 16.0 * qBound(0.0, share, 1.0)));
        }
    }

    /*-----------------------------------------------------*\
    | One reading as big as its area allows                 |
    \*-----------------------------------------------------*/
    struct Reading
    {
        QString     label;
        QString     text;
        double      share;      /* of the ring or bar */
        QColor      color;
        QString     unit;       /* beside a temperature */
    };

    Reading Temperature(const char* label, const char* kind, double celsius, const QColor& own, const Values& v)
    {
        return(Reading { label, Degrees(celsius, v), celsius < 0 ? 0 : celsius / 100.0, TempColor(kind, celsius, own), Unit(v) });
    }

    /* The liquid from 20 C to 50 C */
    Reading Liquid(const QColor& own, const Values& v)
    {
        return(Reading { "LIQUID", Degrees(v.coolant, v, true), v.coolant < 0 ? 0 : qBound(0.04, (v.coolant - 20.0) / 30.0, 1.0), TempColor("liquid", v.coolant, own), Unit(v) });
    }

    void DrawOne(QPainter& p, const QRectF& area, const Reading& reading, const QColor& number)
    {
        double  unit   = qMin(area.width(), area.height()) / 240.0;
        double  radius = 104 * unit;
        QPointF centre(area.center().x(), area.top() + area.height() / 2 + 8 * unit);
        double  size   = reading.text.size() <= 3 ? 86 : (reading.text.size() == 4 ? 72 : 58);

        Ring(p, centre, radius, 13 * unit, reading.share, reading.color);
        Text(p, QRectF(centre.x() - radius, centre.y() - 60 * unit, radius * 2, 100 * unit), reading.text, Font(Display(), size * unit, QFont::Bold), number);
        Text(p, QRectF(centre.x() - radius, centre.y() + 46 * unit, radius * 2, 30 * unit), reading.label, Font(Body(), 22 * unit, QFont::DemiBold), TEXT2);
    }

    /*-----------------------------------------------------*\
    | A temperature is a big number with its unit, smaller  |
    | and lighter, beside it. Anything else is as it is     |
    \*-----------------------------------------------------*/
    bool HasUnit(const QString& text, const QString& unit)
    {
        return(!unit.isEmpty() && text.endsWith(QString::fromUtf8("°")));
    }

    double NumberWidth(const QString& family, double pixels, const QString& text, const QString& unit)
    {
        const QFontMetricsF big(Font(family, pixels, QFont::DemiBold));
        if(!HasUnit(text, unit))
        {
            return(big.horizontalAdvance(text));
        }
        return(big.horizontalAdvance(text.chopped(1)) + pixels * 0.12 + QFontMetricsF(Font(Body(), pixels * 0.52, QFont::Normal)).horizontalAdvance(unit));
    }

    void DrawNumber(QPainter& p, const QRectF& box, const QString& family, double pixels, const Reading& reading, const QColor& color, int flags = Qt::AlignCenter)
    {
        const QFont font = Font(family, pixels, QFont::DemiBold);
        if(!HasUnit(reading.text, reading.unit))
        {
            Text(p, box, reading.text, font, color, flags);
            return;
        }

        const QString       number = reading.text.chopped(1);
        const QFontMetricsF big(font);
        const double        wide = NumberWidth(family, pixels, reading.text, reading.unit);
        const double        x    = (flags & Qt::AlignRight) ? box.right() - wide : (flags & Qt::AlignLeft) ? box.left() : box.center().x() - wide / 2;
        const double        y    = box.center().y() + big.capHeight() / 2;

        p.setPen(color);
        p.setFont(font);
        p.drawText(QPointF(x, y), number);
        p.setFont(Font(Body(), pixels * 0.52, QFont::Normal));
        p.drawText(QPointF(x + big.horizontalAdvance(number) + pixels * 0.12, y), reading.unit);
    }
}

bool Values::operator==(const Values& other) const
{
    auto same = [](double a, double b) { return((a < 0 && b < 0) || std::lround(a * 10) == std::lround(b * 10)); };

    return(fahrenheit == other.fahrenheit && clock12 == other.clock12 && back == other.back
        && same(cpu_load, other.cpu_load) && same(gpu_load, other.gpu_load)
        && same(cpu, other.cpu) && same(gpu, other.gpu) && same(coolant, other.coolant)
        && pump_rpm / 10 == other.pump_rpm / 10 && fan_rpm / 10 == other.fan_rpm / 10
        && now.toString("yyyyMMddHHmm") == other.now.toString("yyyyMMddHHmm"));
}

QImage Background(QSize size, QColor accent, const QString& back)
{
    QImage   image(size, QImage::Format_RGB32);
    QPainter p(&image);
    Backdrop(p, size, accent, back);
    return(image);
}

QStringList Names()
{
    return(QStringList { "custom", "logo", "cpu", "temps", "cooler", "clock", "gpu" });
}

QString Title(const QString& face)
{
    if(face == "custom") return("My layout");
    if(face == "logo")   return("TrapShack RGB");
    if(face == "temps")  return("Dual Temp");
    if(face == "cpu")    return("CPU Temp");
    if(face == "gpu")    return("GPU Temp");
    if(face == "cooler") return("System");
    if(face == "clock")  return("Clock");
    return(face);
}

QImage Render(const QString& face, QSize size, bool round, QColor accent, const Values& values)
{
    QJsonObject layout = QJsonObject::fromVariantMap(AsLayout(face, size, values.coolant >= 0));
    layout["back"]     = values.back;
    return(RenderLayout(layout, size, round, accent, values, false));
}

namespace
{
    /* A reading, and the widest it gets: its box never moves as it changes */
    struct Metric
    {
        Reading     reading;
        QString     widest;
    };

    /* own: the colour it was given, if any */
    Metric MetricOf(const QString& kind, const QColor& own, const QColor& accent, const Values& v)
    {
        const QColor  plain   = own.isValid() ? own : accent;
        const QString degrees = QString::fromUtf8(v.fahrenheit ? "188°" : "88°");

        if(kind == "cpu_load")  return(Metric { Reading { "CPU", Percent(v.cpu_load), v.cpu_load / 100.0, plain, "" }, "100%" });
        if(kind == "gpu_load")  return(Metric { Reading { "GPU", Percent(v.gpu_load), v.gpu_load / 100.0, plain, "" }, "100%" });
        if(kind == "cpu_temp")  return(Metric { Temperature("CPU", "cpu", v.cpu, own, v), degrees });
        if(kind == "gpu_temp")  return(Metric { Temperature("GPU", "gpu", v.gpu, own, v), degrees });
        if(kind == "coolant")   return(Metric { Liquid(own, v), QString::fromUtf8(v.fahrenheit ? "188.8°" : "88.8°") });
        if(kind == "pump")      return(Metric { Reading { "PUMP", Rpm(v.pump_rpm), v.pump_rpm / 3600.0, plain, "" }, "8,888" });
        return(Metric { Reading { "FAN", Rpm(v.fan_rpm), v.fan_rpm / 2400.0, plain, "" }, "8,888" });
    }

    bool IsRow(const QString& kind)
    {
        return(kind == "cpu" || kind == "gpu");
    }

    /* Columns of a CPU or GPU row, in heights of the row: the same for both, so they line up */
    const double ROW_LABEL = 1.25;
    const double ROW_LOAD  = 1.95;
    const double ROW_TEMP  = 1.75;

    QString Family(const QJsonObject& widget)
    {
        const QString font = widget.value("font").toString();
        return(font == "segoe" ? QString("Segoe UI") : font == "clean" ? Body() : Display());
    }

    struct Line
    {
        QString     text;
        QFont       font;
    };

    Line LineOf(const QJsonObject& widget, double height, const Values& v)
    {
        const QString   kind   = widget.value("kind").toString();
        const QString   text   = widget.value("text").toString();
        const QString   family = Family(widget);
        const bool      bold   = widget.value("bold").toBool();
        const auto      styled = [&](QFont font)
        {
            font.setItalic(widget.value("italic").toBool());
            font.setUnderline(widget.value("underline").toBool());
            return(font);
        };
        const QDateTime now = v.now.isValid() ? v.now : QDateTime::currentDateTime();

        if(kind == "time") return(Line { now.toString(v.clock12 ? "h:mm AP" : "HH:mm").section(' ', 0, 0), styled(Font(family, height * 0.95, bold ? QFont::Black : QFont::Bold)) });
        if(kind == "date") return(Line { QLocale(QLocale::English).toString(now.date(), "dddd d MMMM"), styled(Font(family, height * 0.72, bold ? QFont::ExtraBold : QFont::DemiBold)) });
        return(Line { text.isEmpty() ? QString("Text") : text, styled(Font(family, height * 0.78, bold ? QFont::ExtraBold : QFont::DemiBold)) });
    }

    /* How a reading went, newest on the right. A flat line at first */
    void DrawPast(QPainter& p, const QRectF& area, const Past* past, const QString& kind, double share, const QColor& color)
    {
        const std::deque<float>* seen = past != nullptr ? past->Of(kind) : nullptr;
        QList<float>             points;
        if(seen != nullptr) points = QList<float>(seen->begin(), seen->end());
        if(points.isEmpty()) points.append((float)qBound(0.0, share, 1.0));
        if(points.size() == 1) points.append(points.first());

        /* The part of the scale it moved in, never so little that a flicker looks like a storm */
        const auto   ends = std::minmax_element(points.begin(), points.end());
        const double low  = *ends.first, high = *ends.second, span = qMax(0.12, high - low), foot = (low + high - span) / 2;

        QPolygonF    line;
        for(int i = 0; i < points.size(); i++)
        {
            line << QPointF(area.left() + area.width() * i / (points.size() - 1), area.bottom() - area.height() * (0.10 + 0.80 * (points[i] - foot) / span));
        }
        QPainterPath path(line.first());
        for(int i = 1; i < line.size(); i++)
        {
            const double half = (line[i].x() - line[i - 1].x()) / 2;
            path.cubicTo(line[i - 1] + QPointF(half, 0), line[i] - QPointF(half, 0), line[i]);
        }
        const double width = qMax(1.0, area.width() * 0.012);
        for(const auto& pass : { std::pair<double, double>(4.0, 0.12), std::pair<double, double>(2.2, 0.25), std::pair<double, double>(1.0, 1.0) })
        {
            QColor own = color;
            own.setAlphaF((float)pass.second);
            p.strokePath(path, QPen(own, width * pass.first, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
    }

    /* What a reading is of, drawn in lines on a square of 24 */
    void DrawSign(QPainter& p, const QRectF& box, const QString& kind, const QColor& glow)
    {
        QPainterPath sign;
        if(kind == "coolant")
        {
            sign.moveTo(12, 2.4);
            sign.cubicTo(12, 2.4, 5, 10, 5, 14.6);
            sign.cubicTo(5, 18.6, 8.2, 21.6, 12, 21.6);
            sign.cubicTo(15.8, 21.6, 19, 18.6, 19, 14.6);
            sign.cubicTo(19, 10, 12, 2.4, 12, 2.4);
        }
        else if(kind == "pump" || kind == "fan")
        {
            sign.addEllipse(QPointF(12, 12), 10, 10);
            sign.addEllipse(QPointF(12, 12), 2, 2);
            for(int i = 0; i < 5; i++)
            {
                QPainterPath blade(QPointF(0, -2));
                blade.cubicTo(-1, -5, 1, -8, 4.6, -8);
                sign.addPath(QTransform().translate(12, 12).rotate(72.0 * i).map(blade));
            }
        }
        else if(kind.startsWith("gpu"))
        {
            sign.addRoundedRect(QRectF(2.4, 5.6, 20.2, 12.4), 1, 1);
            sign.addEllipse(QPointF(8.4, 11.8), 3, 3);
            sign.addEllipse(QPointF(16.8, 11.8), 3, 3);
            sign.moveTo(1.2, 4.6);
            sign.lineTo(1.2, 21.2);
            sign.moveTo(5.4, 18);
            sign.lineTo(5.4, 20.2);
            sign.lineTo(12, 20.2);
            sign.lineTo(12, 18);
        }
        else
        {
            sign.addRoundedRect(QRectF(4.8, 4.8, 14.4, 14.4), 1.2, 1.2);
            for(const double at : { 7.6, 10.5, 13.5, 16.4 })
            {
                for(const double end : { 1.4, 21.4 })
                {
                    sign.moveTo(at, end);
                    sign.lineTo(at, end + 1.2);
                    sign.moveTo(end, at);
                    sign.lineTo(end + 1.2, at);
                }
            }
        }
        p.save();
        p.translate(box.topLeft());
        p.scale(box.width() / 24.0, box.height() / 24.0);
        if(glow.isValid())
        {
            QColor halo = glow;
            halo.setAlphaF(0.20f);
            p.strokePath(sign, QPen(halo, 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        p.strokePath(sign, QPen(TEXT, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.restore();
    }

    void DrawWidget(QPainter& p, const QJsonObject& widget, QSize size, const QColor& accent, const Values& v)
    {
        const QString named  = widget.value("text").toString();
        const QString kind   = widget.value("kind").toString();
        const QString family = Family(widget);
        const QRectF  box    = WidgetBox(widget, size, v);
        const double  h      = box.height();
        const QColor  chosen = QColor(widget.value("colour").toString());
        const QColor  plain  = chosen.isValid() ? chosen : TEXT;
        const QColor  lit    = QColor(widget.value("light").toString());
        const QColor  light  = lit.isValid() ? lit : chosen.isValid() ? chosen : accent;     /* the ring, bar or line */

        if(kind == "logo")
        {
            TrapShackLogoItem::Draw(&p, box, TrapShackLogoItem::Ring, chosen.isValid() ? chosen : accent);
            return;
        }
        if(kind == "wordmark")
        {
            TrapShackWordmarkItem::Draw(&p, box, TrapShackWordmarkItem::Stacked, chosen.isValid() ? chosen : accent);
            return;
        }

        if(IsRow(kind))
        {
            const bool   cpu  = kind == "cpu";
            const double temp = cpu ? v.cpu : v.gpu;
            const QFont  big  = Font(family, h * 0.80, QFont::Bold);

            Text(p, QRectF(box.left(), box.top(), h * ROW_LABEL, h), !named.isEmpty() ? named : cpu ? "CPU" : "GPU", Font(Body(), h * 0.44, QFont::DemiBold), TEXT2, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, QRectF(box.left() + h * ROW_LABEL, box.top(), h * ROW_LOAD, h), Percent(cpu ? v.cpu_load : v.gpu_load), big, plain, Qt::AlignRight | Qt::AlignVCenter);
            Text(p, QRectF(box.right() - h * ROW_TEMP, box.top(), h * ROW_TEMP, h), Degrees(temp, v), big,
                 temp < 0 ? TEXT2 : TempColor(cpu ? "cpu" : "gpu", temp, chosen), Qt::AlignRight | Qt::AlignVCenter);
            return;
        }

        if(kind == "time" || kind == "date" || kind == "text")
        {
            const Line line = LineOf(widget, h, v);
            Text(p, box, line.text, line.font, kind == "date" && !chosen.isValid() ? TEXT2 : plain);
            return;
        }

        const QString style  = widget.value("style").toString();
        Metric        metric = MetricOf(kind, lit.isValid() ? lit : chosen, accent, v);
        /* The number: the colour given to it, a temperature's own, or plain */
        const bool    warmth = !metric.reading.unit.isEmpty() && !chosen.isValid();
        const QColor  degree = warmth ? MetricOf(kind, QColor(), accent, v).reading.color : TEXT;
        const QColor  figure = chosen.isValid() ? chosen : degree;

        if(!named.isEmpty())
        {
            metric.reading.label = named;
        }

        if(style == "plain")
        {
            DrawNumber(p, box, family, h * 0.95, metric.reading, figure);
            return;
        }

        if(style == "bar")
        {
            const QRectF words(box.left(), box.top(), box.width(), h * 0.62);
            const QRectF track(box.left(), box.top() + h * 0.74, box.width(), h * 0.22);
            QRectF       full = track;
            full.setWidth(qMax(track.height(), track.width() * qBound(0.0, metric.reading.share, 1.0)));

            Text(p, words, metric.reading.label, Font(Body(), h * 0.36, QFont::DemiBold), TEXT2, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, words, metric.reading.text, Font(family, h * 0.56, QFont::Bold), degree, Qt::AlignRight | Qt::AlignVCenter);
            p.setPen(Qt::NoPen);
            p.setBrush(TRACK);
            p.drawRoundedRect(track, track.height() / 2, track.height() / 2);
            if(metric.reading.share > 0)
            {
                p.setBrush(metric.reading.color);
                p.drawRoundedRect(full, track.height() / 2, track.height() / 2);
            }
            return;
        }

        if(style == "row")
        {
            Text(p, box, metric.reading.label, Font(Body(), h * 0.34, QFont::Medium), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            DrawNumber(p, box, family, h * 0.62, metric.reading, figure, Qt::AlignRight | Qt::AlignVCenter);
            return;
        }

        if(style == "meter")
        {
            const double words = qMin(h * 0.40, box.width() * 0.075);
            const QRectF track(box.left() + box.width() * 0.30, box.center().y() - words * 0.28, box.width() * 0.42, words * 0.56);
            QRectF       full = track;
            full.setWidth(qMax(track.height(), track.width() * qBound(0.0, metric.reading.share, 1.0)));

            Text(p, box, metric.reading.label, Font(Body(), words, QFont::Medium), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, box, metric.reading.text, Font(family, words, QFont::DemiBold), figure, Qt::AlignRight | Qt::AlignVCenter);
            p.setPen(Qt::NoPen);
            p.setBrush(TRACK);
            p.drawRoundedRect(track, 2, 2);
            if(metric.reading.share > 0)
            {
                p.setBrush(metric.reading.color);
                p.drawRoundedRect(full, 2, 2);
            }
            return;
        }

        if(style == "ring")
        {
            DrawOne(p, box, metric.reading, degree);
            return;
        }

        if(style == "graph")
        {
            Text(p, QRectF(box.left(), box.top(), box.width(), h * 0.30), metric.reading.label, Font(Body(), h * 0.20, QFont::DemiBold), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            DrawNumber(p, QRectF(box.left(), box.top(), box.width(), h * 0.30), family, h * 0.24, metric.reading, figure, Qt::AlignRight | Qt::AlignVCenter);
            DrawPast(p, box.adjusted(0, h * 0.38, 0, 0), v.past, kind, metric.reading.share, light);
            return;
        }

        if(style == "card" || style == "level")
        {
            const bool   level = style == "level";
            const double side  = h * 0.34, left = box.left() + side * 1.32;
            DrawSign(p, QRectF(box.left(), box.top() + h * (level ? 0.15 : 0.02), side, side), kind, level ? QColor() : light);
            Text(p, QRectF(left, box.top(), box.right() - left, h * 0.22), metric.reading.label, Font(Body(), h * 0.19, QFont::Medium), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            DrawNumber(p, QRectF(left - h * 0.02, box.top() + h * 0.24, box.right() - left, h * 0.40), family, h * 0.42, metric.reading, figure, Qt::AlignLeft | Qt::AlignVCenter);
            if(!level)
            {
                DrawPast(p, QRectF(box.left(), box.top() + h * 0.74, box.width(), h * 0.26), v.past, kind, metric.reading.share, light);
                return;
            }
            const QRectF track(box.left(), box.top() + h * 0.84, box.width(), h * 0.035);
            QRectF       full = track;
            full.setWidth(qMax(track.height(), track.width() * qBound(0.0, metric.reading.share, 1.0)));
            p.setPen(Qt::NoPen);
            p.setBrush(TRACK);
            p.drawRoundedRect(track, track.height() / 2, track.height() / 2);
            if(metric.reading.share > 0)
            {
                p.setBrush(light);
                p.drawRoundedRect(full, track.height() / 2, track.height() / 2);
            }
            return;
        }

        Text(p, QRectF(box.left(), box.top(), box.width(), h * 0.24), metric.reading.label, Font(Body(), h * 0.21, QFont::Medium), TEXT);
        DrawNumber(p, QRectF(box.left(), box.top() + h * 0.26, box.width(), h * 0.74), family, h * 0.70, metric.reading, figure);
    }

    QVariantMap Widget(const char* kind, int x, int y, int height, const char* style = "number")
    {
        return(QVariantMap { { "kind", kind }, { "style", style }, { "x", x }, { "y", y }, { "size", height } });
    }
}

QRectF WidgetBox(const QJsonObject& widget, QSize size, const Values& values)
{
    const QString kind = widget.value("kind").toString();
    const QString family = Family(widget);
    const double  h    = qMin(size.width(), size.height()) * widget.value("size").toInt() / 100.0;
    double        w    = h;

    if(kind == "logo")
    {
        w = h;
    }
    else if(kind == "wordmark")
    {
        w = h * TrapShackWordmarkItem::Shape();
    }
    else if(IsRow(kind))
    {
        w = h * (ROW_LABEL + ROW_LOAD + ROW_TEMP);
    }
    else if(kind == "time" || kind == "date" || kind == "text")
    {
        const Line line = LineOf(widget, h, values);
        w = QFontMetricsF(line.font).horizontalAdvance(kind == "time" ? QString("08:00") : line.text) + h * 0.1;
    }
    else if(widget.value("style").toString() == "bar")
    {
        w = h * 5.0;
    }
    else if(widget.value("style").toString() == "row")
    {
        w = qMin(h * 3.8, size.width() * 0.82);
    }
    else if(widget.value("style").toString() == "meter")
    {
        w = qMin(h * 6.4, size.width() * 0.82);
    }
    else if(widget.value("style").toString() == "graph")
    {
        w = h * 2.2;
    }
    else if(widget.value("style").toString() == "card" || widget.value("style").toString() == "level")
    {
        const Metric  metric = MetricOf(kind, TEXT, TEXT, values);
        const QString widest = metric.reading.unit.isEmpty() ? metric.widest : MetricOf("coolant", TEXT, TEXT, values).widest;       /* cards of temperatures are all as wide */
        w = h * 0.34 * 1.32 + NumberWidth(family, h * 0.42, widest, metric.reading.unit) + h * 0.04;
    }
    else if(widget.value("style").toString() != "ring")
    {
        const Metric metric = MetricOf(kind, TEXT, TEXT, values);
        w = NumberWidth(family, h * (widget.value("style").toString() == "plain" ? 0.95 : 0.70), metric.widest, metric.reading.unit) + h * 0.1;
    }

    QRectF box(0, 0, w, h);
    box.moveCenter(QPointF(size.width() * widget.value("x").toInt() / 1000.0, size.height() * widget.value("y").toInt() / 1000.0));
    return(box);
}

QVariantList WidgetKinds()
{
    auto kind = [](const char* name, const char* title, bool ring) { return(QVariantMap { { "kind", name }, { "title", title }, { "ring", ring } }); };

    return(QVariantList {
        kind("gpu",      "GPU row: usage and temperature", false), kind("cpu",      "CPU row: usage and temperature", false),
        kind("gpu_load", "GPU usage", true),                       kind("cpu_load", "CPU usage", true),
        kind("gpu_temp", "GPU temperature", true),                 kind("cpu_temp", "CPU temperature", true),
        kind("coolant",  "Liquid temperature", true),              kind("pump",     "Pump speed", true),
        kind("fan",      "Cooler fan speed", true),                kind("time",     "Clock", false),
        kind("date",     "Date", false),                           kind("text",     "Text", false),
        kind("logo",     "TrapShack logo", false),
        kind("wordmark", "TrapShack RGB name", false),
    });
}

QVariantMap AsLayout(const QString& face, QSize size, bool cooling)
{
    const bool   lying = size.width() > 2 * size.height(), standing = size.height() > 2 * size.width();
    QVariantList widgets;

    /* The same letters all over, whatever the widget is */
    const auto add = [&](const char* kind, int x, int y, int height, const char* style = "number")
    {
        QVariantMap widget = Widget(kind, x, y, height, style);
        widget["font"]     = "clean";
        widgets.append(widget);
    };

    if(face == "logo")
    {
        /* As large as it fits, with room at its sides */
        const int fits = (int)(80.0 * size.width() / TrapShackWordmarkItem::Shape() / qMin(size.width(), size.height()));
        add("wordmark", 500, 500, qMin(62, fits));
    }
    else if(face == "clock")
    {
        /* On a bar the temperatures sit next to it */
        add("time", lying ? 250 : 500, lying ? 430 : standing ? 250 : 440, lying ? 56 : standing ? 38 : 42);
        add("date", lying ? 250 : 500, lying ? 790 : standing ? 335 : 660, lying ? 14 : standing ? 8 : 10);
        if(lying || standing)
        {
            add("cpu_temp", lying ? 630 : 500, lying ? 500 : 580, 52);
            add("gpu_temp", lying ? 870 : 500, lying ? 500 : 820, 52);
        }
    }
    else if(face == "cpu" || face == "gpu")
    {
        add(face == "cpu" ? "cpu_temp" : "gpu_temp", 500, 500, lying ? 80 : 68);
    }
    else if(face == "cooler")
    {
        const std::vector<const char*> parts = cooling ? std::vector<const char*> { "cpu_load", "gpu_load", "coolant", "pump", "fan" } : std::vector<const char*> { "cpu_load", "gpu_load", "cpu_temp", "gpu_temp" };
        const int                      count = (int)parts.size(), lines = (count + 1) / 2, step = lying ? 860 / lines : standing ? 120 : 860 / count;
        for(int i = 0; i < count; i++)
        {
            if(lying) add(parts[i], i < lines ? 265 : 735, 500 + (2 * (i % lines) - lines + 1) * step / 2, 24, "meter");
            else      add(parts[i], 500, 500 + (2 * i - count + 1) * step / 2, standing ? 30 : 860 / count / 10, "meter");
        }
    }
    else
    {
        const std::vector<const char*> parts = cooling ? std::vector<const char*> { "cpu_temp", "gpu_temp", "coolant" } : std::vector<const char*> { "cpu_temp", "gpu_temp" };
        const int                      count = (int)parts.size();
        for(int i = 0; i < count; i++)
        {
            const int at = 1000 * (2 * i + 1) / (2 * count);
            if(lying)         add(parts[i], at, 500, 62);
            else if(standing) add(parts[i], 500, at, 58);
            else              add(parts[i], 500, 500 + (2 * i - count + 1) * 143, 28, "row");
        }
    }
    return(QVariantMap { { "widgets", widgets } });
}

QVariantList Templates(QSize size, bool cooling)
{
    auto start = [](const char* title, const char* group, const QVariantList& widgets, const char* back) { return(QVariantMap { { "title", title }, { "group", group }, { "widgets", widgets }, { "back", back } }); };
    const char* third = cooling ? "coolant" : "gpu_load";

    if(size.width() > 2 * size.height())        /* a bar on its side, like the Turzx */
    {
        return(QVariantList {
            start("Temperatures", "system",   { Widget("cpu_temp", 155, 500, 60, "level"), Widget("gpu_temp", 500, 500, 60, "level"), Widget(third, 845, 500, 60, "level") }, "pillars"),
            start("Rings",     "performance", { Widget("cpu_temp", 167, 500, 88, "ring"), Widget("gpu_temp", 500, 500, 88, "ring"), Widget(third, 833, 500, 88, "ring") }, "black"),
            start("Logo",      "minimal",     { Widget("cpu_temp", 190, 500, 62), Widget("logo", 500, 500, 78), Widget("gpu_temp", 810, 500, 62) }, "wave"),
            start("GPU first", "performance", { Widget("gpu_load", 250, 500, 84), Widget("cpu", 730, 310, 32), Widget("gpu", 730, 690, 32) }, "wave"),
            start("Graphs",    "performance", { Widget("cpu_load", 260, 500, 72, "graph"), Widget("gpu_load", 740, 500, 72, "graph") }, "graphite"),
            start("Clock and usage", "system", { Widget("time", 250, 420, 62), Widget("date", 250, 790, 14), Widget("cpu", 730, 310, 32), Widget("gpu", 730, 690, 32) }, "wave"),
            start("Bars",      "performance", { Widget("cpu_load", 265, 300, 26, "bar"), Widget("cpu_temp", 265, 700, 26, "bar"), Widget("gpu_load", 735, 300, 26, "bar"), Widget("gpu_temp", 735, 700, 26, "bar") }, "wave"),
            start("Dashboard", "system",      { Widget("time", 180, 420, 50), Widget("date", 180, 740, 12), Widget("cpu_load", 460, 500, 74, "ring"), Widget("gpu_load", 660, 500, 74, "ring"), Widget("gpu_temp", 860, 500, 74, "ring") }, "wave"),
            start("Usage",     "minimal",     { Widget("cpu_load", 250, 500, 60, "plain"), Widget("gpu_load", 750, 500, 60, "plain") }, "black"),
        });
    }
    if(size.height() > 2 * size.width())        /* standing up */
    {
        return(QVariantList {
            start("Temperatures", "system",   { Widget("cpu_temp", 500, 167, 56, "level"), Widget("gpu_temp", 500, 500, 56, "level"), Widget(third, 500, 833, 56, "level") }, "pillars"),
            start("Rings",     "performance", { Widget("cpu_temp", 500, 180, 78, "ring"), Widget("gpu_temp", 500, 500, 78, "ring"), Widget(third, 500, 820, 78, "ring") }, "black"),
            start("Logo",      "minimal",     { Widget("cpu_temp", 500, 200, 46), Widget("logo", 500, 500, 72), Widget("gpu_temp", 500, 800, 46) }, "wave"),
            start("GPU first", "performance", { Widget("gpu_load", 500, 270, 50), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }, "wave"),
            start("Graphs",    "performance", { Widget("cpu_load", 500, 300, 38, "graph"), Widget("gpu_load", 500, 700, 38, "graph") }, "graphite"),
            start("Clock and usage", "system", { Widget("time", 500, 230, 36), Widget("date", 500, 340, 8), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }, "wave"),
            start("Bars",      "performance", { Widget("cpu_load", 500, 200, 17, "bar"), Widget("cpu_temp", 500, 400, 17, "bar"), Widget("gpu_load", 500, 600, 17, "bar"), Widget("gpu_temp", 500, 800, 17, "bar") }, "wave"),
            start("Dashboard", "system",      { Widget("time", 500, 130, 36), Widget("date", 500, 215, 8), Widget("cpu_load", 500, 400, 66, "ring"), Widget("gpu_load", 500, 610, 66, "ring"), Widget("gpu_temp", 500, 820, 66, "ring") }, "wave"),
            start("Usage",     "minimal",     { Widget("cpu_load", 500, 350, 42, "plain"), Widget("gpu_load", 500, 650, 42, "plain") }, "black"),
        });
    }
    return(QVariantList {
        start("CPU and GPU", "system",      { Widget("cpu_temp", 270, 420, 42), Widget("gpu_temp", 730, 420, 42) }, "silk"),
        start("Gauge",       "performance", { Widget("cpu_temp", 500, 500, 88, "ring") }, "black"),
        start("Logo and temperature", "minimal", { Widget("logo", 500, 330, 50), Widget("cpu_temp", 500, 780, 34) }, "angular"),
        start("GPU first",   "performance", { Widget("gpu_load", 500, 310, 46), Widget("cpu", 500, 680, 17), Widget("gpu", 500, 860, 17) }, "graphite"),
        start("Rings",       "performance", { Widget("cpu_temp", 270, 500, 60, "ring"), Widget("gpu_temp", 730, 500, 60, "ring") }, "black"),
        start("Graphs",      "performance", { Widget("cpu_load", 500, 270, 38, "graph"), Widget("gpu_load", 500, 730, 38, "graph") }, "graphite"),
        start("Clock and usage", "system",  { Widget("time", 500, 280, 36), Widget("date", 500, 500, 10), Widget("cpu", 500, 700, 15), Widget("gpu", 500, 860, 15) }, "wave"),
        start("Bars",        "performance", { Widget("cpu_load", 500, 160, 17, "bar"), Widget("cpu_temp", 500, 387, 17, "bar"), Widget("gpu_load", 500, 613, 17, "bar"), Widget("gpu_temp", 500, 840, 17, "bar") }, "black"),
        start("Usage",       "minimal",     { Widget("cpu_load", 500, 300, 36, "plain"), Widget("gpu_load", 500, 700, 36, "plain") }, "black"),
    });
}

bool HasGraph(const QJsonObject& layout)
{
    const QJsonArray widgets = layout.value("widgets").toArray();
    return(std::any_of(widgets.begin(), widgets.end(), [](const QJsonValue& entry)
    {
        const QString style = entry.toObject().value("style").toString();
        return(style == "graph" || style == "card");
    }));
}

bool Past::Add(const Values& v)
{
    if(since.isValid() && since.elapsed() < EVERY_MS)
    {
        return(false);
    }
    since.start();

    for(const char* kind : { "cpu_temp", "gpu_temp", "cpu_load", "gpu_load", "coolant", "pump", "fan" })
    {
        std::deque<float>& own = seen[kind];
        own.push_back((float)qBound(0.0, MetricOf(kind, TEXT, TEXT, v).reading.share, 1.0));
        if(own.size() > MOST) own.pop_front();
    }
    return(true);
}

const std::deque<float>* Past::Of(const QString& kind) const
{
    const auto at = seen.find(kind);
    return(at == seen.end() ? nullptr : &at->second);
}

QImage RenderLayout(const QJsonObject& layout, QSize size, bool round, QColor accent, const Values& values, bool clear)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    if(round)
    {
        const double side = qMin(size.width(), size.height());
        QPainterPath circle;
        circle.addEllipse(QPointF(size.width() / 2.0, size.height() / 2.0), side / 2, side / 2);
        p.setClipPath(circle);
    }
    if(!clear)
    {
        Backdrop(p, size, accent, layout.value("back").toString());
    }

    for(const QJsonValue& entry : layout.value("widgets").toArray())
    {
        const QJsonObject widget = entry.toObject();
        if(!widget.value("hidden").toBool()) DrawWidget(p, widget, size, accent, values);
    }
    return(image);
}

QImage ToImage(const aio::Frame& frame)
{
    return(QImage(frame.rgba.data(), frame.width, frame.height, frame.width * 4, QImage::Format_RGBA8888).copy());
}

aio::Frame ToFrame(const QImage& image)
{
    QImage     rgba = image.convertToFormat(QImage::Format_RGBA8888);
    aio::Frame frame((uint16_t)qBound(0, rgba.width(), 65535), (uint16_t)qBound(0, rgba.height(), 65535));

    for(int y = 0; y < frame.height; y++)
    {
        memcpy(&frame.rgba[(size_t)y * frame.width * 4], rgba.constScanLine(y), (size_t)frame.width * 4);
    }
    return(frame);
}

QImage Shown(const aio::Frame& frame)
{
    std::vector<uint8_t> bgr = aio::ToBgr888(frame);
    QImage               shown(frame.width, frame.height, QImage::Format_RGB888);

    for(int y = 0; y < shown.height() && !bgr.empty(); y++)
    {
        uchar*         line = shown.scanLine(y);
        const uint8_t* from = &bgr[(size_t)y * frame.width * 3];

        for(int x = 0; x < shown.width(); x++)
        {
            line[x * 3 + 0] = from[x * 3 + 2];
            line[x * 3 + 1] = from[x * 3 + 1];
            line[x * 3 + 2] = from[x * 3 + 0];
        }
    }
    return(shown);
}

}
