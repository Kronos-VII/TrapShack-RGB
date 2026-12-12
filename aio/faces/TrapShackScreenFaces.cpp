/*---------------------------------------------------------*\
| TrapShackScreenFaces.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreenFaces.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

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
    const QColor    WARM(251, 191, 36);
    const QColor    HOT(248, 113, 113);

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

    /* Temperatures wear the accent until they're warm or hot (as in the app) */
    QColor TempColor(double celsius, const QColor& accent, double warm, double hot)
    {
        return(celsius >= hot ? HOT : (celsius >= warm ? WARM : accent));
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

    QString Rpm(int rpm)
    {
        return(rpm < 0 ? QString::fromUtf8("—") : QLocale(QLocale::English).toString(rpm));
    }

    void Text(QPainter& p, const QRectF& box, const QString& text, const QFont& font, const QColor& color, int flags = Qt::AlignCenter)
    {
        p.setFont(font);
        p.setPen(color);
        p.drawText(box, flags, text);
    }

    /* A soft glow of the accent behind everything */
    void Backdrop(QPainter& p, const QRectF& area, const QColor& accent)
    {
        p.fillRect(area, BACKGROUND);

        QRadialGradient glow(area.center().x(), area.top() - area.height() * 0.15, area.width() * 0.9);
        QColor          inner = accent;
        inner.setAlpha(60);
        glow.setColorAt(0.0, inner);
        glow.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(area, glow);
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
        double      share;      /* of the ring */
        QColor      color;
    };

    Reading Temperature(const char* label, double celsius, const QColor& accent, const Values& v)
    {
        return(Reading { label, Degrees(celsius, v), celsius < 0 ? 0 : celsius / 100.0, TempColor(celsius, accent, 70, 85) });
    }

    /* The liquid from 20 C to 50 C */
    Reading Liquid(const QColor& accent, const Values& v)
    {
        return(Reading { "LIQUID", Degrees(v.coolant, v, true), v.coolant < 0 ? 0 : qBound(0.04, (v.coolant - 20.0) / 30.0, 1.0), TempColor(v.coolant, accent, 38, 45) });
    }

    void DrawOne(QPainter& p, const QRectF& area, const Reading& reading)
    {
        double  unit   = qMin(area.width(), area.height()) / 240.0;
        double  radius = 104 * unit;
        QPointF centre(area.center().x(), area.top() + area.height() / 2 + 8 * unit);
        double  size   = reading.text.size() <= 3 ? 86 : (reading.text.size() == 4 ? 72 : 58);

        Ring(p, centre, radius, 13 * unit, reading.share, reading.color);
        Text(p, QRectF(centre.x() - radius, centre.y() - 60 * unit, radius * 2, 100 * unit), reading.text, Font(Display(), size * unit, QFont::Bold), TEXT);
        Text(p, QRectF(centre.x() - radius, centre.y() + 46 * unit, radius * 2, 30 * unit), reading.label, Font(Body(), 22 * unit, QFont::DemiBold), TEXT2);
    }

    /*-----------------------------------------------------*\
    | A bar, like the Turzx: equal parts along its length   |
    \*-----------------------------------------------------*/
    bool IsBar(const QRectF& area)
    {
        return(qMax(area.width(), area.height()) > 2 * qMin(area.width(), area.height()));
    }

    QRectF Part(const QRectF& area, int index, int count)
    {
        double gap  = qMin(area.width(), area.height()) * 0.04;
        QRectF part = area.width() > area.height() ? QRectF(area.left() + area.width() * index / count, area.top(), area.width() / count, area.height())
                                                   : QRectF(area.left(), area.top() + area.height() * index / count, area.width(), area.height() / count);
        return(part.adjusted(gap, gap, -gap, -gap));
    }

    void DrawReadings(QPainter& p, const QRectF& area, const std::vector<Reading>& readings)
    {
        for(size_t i = 0; i < readings.size(); i++)
        {
            DrawOne(p, Part(area, (int)i, (int)readings.size()), readings[i]);
        }
    }

    /*-----------------------------------------------------*\
    | System: CPU and GPU rings, the coolant underneath     |
    \*-----------------------------------------------------*/
    void DrawTemps(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
        if(IsBar(area))
        {
            std::vector<Reading> readings { Temperature("CPU", v.cpu, accent, v), Temperature("GPU", v.gpu, accent, v) };
            if(v.coolant >= 0)
            {
                readings.push_back(Liquid(accent, v));
            }
            DrawReadings(p, area, readings);
            return;
        }

        double unit   = qMin(area.width() / 320.0, area.height() / 240.0);
        double radius = 52 * unit;
        double y      = area.top() + area.height() * 0.43;

        const struct { const char* label; double t; double x; } rings[] =
        {
            { "CPU", v.cpu, area.left() + area.width() * 0.27 },
            { "GPU", v.gpu, area.left() + area.width() * 0.73 },
        };

        for(const auto& ring : rings)
        {
            QColor color = TempColor(ring.t, accent, 70, 85);
            Ring(p, QPointF(ring.x, y), radius, 9 * unit, ring.t < 0 ? 0 : ring.t / 100.0, color);
            Text(p, QRectF(ring.x - radius, y - radius * 0.62, radius * 2, radius * 1.1), Degrees(ring.t, v), Font(Display(), (v.fahrenheit ? 32 : 38) * unit, QFont::Bold), TEXT);
            Text(p, QRectF(ring.x - radius, y + radius * 0.38, radius * 2, radius * 0.5), ring.label, Font(Body(), 13 * unit, QFont::DemiBold), TEXT2);
        }

        QRectF line(area.left(), area.top() + area.height() * 0.78, area.width(), area.height() * 0.14);
        QString coolant = v.coolant < 0 ? QString() : QString("LIQUID  ") + Degrees(v.coolant, v, true);
        Text(p, line, coolant, Font(Body(), 16 * unit, QFont::DemiBold), v.coolant < 0 ? TEXT2 : TempColor(v.coolant, accent, 38, 45));
    }

    /*-----------------------------------------------------*\
    | Cooler: the coolant big, pump and fan speeds below    |
    \*-----------------------------------------------------*/
    void DrawCooler(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
        if(IsBar(area))
        {
            /* Rings run to 3,600 and 2,400 rpm: about what these pumps and fans reach */
            DrawReadings(p, area, { Liquid(accent, v),
                                    Reading { "PUMP RPM", Rpm(v.pump_rpm), v.pump_rpm < 0 ? 0 : v.pump_rpm / 3600.0, accent },
                                    Reading { "FAN RPM",  Rpm(v.fan_rpm),  v.fan_rpm < 0 ? 0 : v.fan_rpm / 2400.0,   accent } });
            return;
        }

        double unit = qMin(area.width() / 320.0, area.height() / 240.0);

        Text(p, QRectF(area.left(), area.top() + area.height() * 0.08, area.width(), area.height() * 0.12), "LIQUID",
             Font(Body(), 13 * unit, QFont::DemiBold), TEXT2);
        Text(p, QRectF(area.left(), area.top() + area.height() * 0.17, area.width(), area.height() * 0.42), Degrees(v.coolant, v, true),
             Font(Display(), (v.fahrenheit ? 70 : 78) * unit, QFont::Bold), v.coolant < 0 ? TEXT2 : TempColor(v.coolant, accent, 38, 45));

        /* A thin bar: 20 C to 50 C */
        QRectF bar(area.left() + area.width() * 0.18, area.top() + area.height() * 0.62, area.width() * 0.64, 5 * unit);
        p.setPen(Qt::NoPen);
        p.setBrush(TRACK);
        p.drawRoundedRect(bar, bar.height() / 2, bar.height() / 2);
        if(v.coolant >= 0)
        {
            QRectF filled = bar;
            filled.setWidth(bar.width() * qBound(0.04, (v.coolant - 20.0) / 30.0, 1.0));
            p.setBrush(TempColor(v.coolant, accent, 38, 45));
            p.drawRoundedRect(filled, bar.height() / 2, bar.height() / 2);
        }

        const struct { const char* label; int rpm; double x; } stats[] =
        {
            { "PUMP", v.pump_rpm, area.left() + area.width() * 0.08 },
            { "FAN",  v.fan_rpm,  area.left() + area.width() * 0.52 },
        };
        for(const auto& stat : stats)
        {
            QRectF box(stat.x, area.top() + area.height() * 0.70, area.width() * 0.40, area.height() * 0.24);
            Text(p, QRectF(box.left(), box.top(), box.width(), box.height() * 0.4), stat.label, Font(Body(), 12 * unit, QFont::DemiBold), TEXT2);
            Text(p, QRectF(box.left(), box.top() + box.height() * 0.36, box.width(), box.height() * 0.6), Rpm(stat.rpm) + (stat.rpm < 0 ? "" : " rpm"),
                 Font(Display(), 22 * unit, QFont::Bold), TEXT);
        }
    }

    /*-----------------------------------------------------*\
    | Clock: the time big, the date and CPU under it. On a  |
    | bar the temperatures sit next to it instead.          |
    \*-----------------------------------------------------*/
    void DrawClock(QPainter& p, const QRectF& whole, const QColor& accent, const Values& v)
    {
        const bool bar  = IsBar(whole);
        QRectF     area = whole;

        if(bar)
        {
            /* The usual shape in the middle of its half, a little lower for want of the CPU line */
            const QRectF half   = Part(whole, 0, 2);
            const double height = qMin(half.height(), half.width() * 0.75);
            area = QRectF(0, 0, height / 0.75, height);
            area.moveCenter(half.center() + QPointF(0, height * 0.09));
        }

        double unit = qMin(area.width() / 320.0, area.height() / 240.0);
        QDateTime now = v.now.isValid() ? v.now : QDateTime::currentDateTime();

        Text(p, QRectF(area.left(), area.top() + area.height() * 0.14, area.width(), area.height() * 0.44), now.toString(v.clock12 ? "h:mm AP" : "HH:mm").section(' ', 0, 0),
             Font(Display(), 84 * unit, QFont::Bold), TEXT);
        Text(p, QRectF(area.left(), area.top() + area.height() * 0.56, area.width(), area.height() * 0.12),
             QLocale(QLocale::English).toString(now.date(), "dddd d MMMM").toUpper(), Font(Body(), 13 * unit, QFont::DemiBold), TEXT2);

        if(bar)
        {
            DrawReadings(p, Part(whole, 1, 2), { Temperature("CPU", v.cpu, accent, v), Temperature("GPU", v.gpu, accent, v) });
            return;
        }

        QString cpu = QString("CPU  ") + Degrees(v.cpu, v);
        QFont   chip_font = Font(Body(), 15 * unit, QFont::DemiBold);
        double  chip_w = QFontMetricsF(chip_font).horizontalAdvance(cpu) + 28 * unit;
        QRectF  chip(area.center().x() - chip_w / 2, area.top() + area.height() * 0.74, chip_w, 30 * unit);
        QColor  tint = TempColor(v.cpu, accent, 70, 85);
        QColor  fill = tint;
        fill.setAlpha(46);

        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawRoundedRect(chip, chip.height() / 2, chip.height() / 2);
        Text(p, chip, cpu, chip_font, v.cpu < 0 ? TEXT2 : tint);
    }
}

bool Values::operator==(const Values& other) const
{
    auto same = [](double a, double b) { return((a < 0 && b < 0) || std::lround(a * 10) == std::lround(b * 10)); };

    return(fahrenheit == other.fahrenheit && clock12 == other.clock12
        && same(cpu_load, other.cpu_load) && same(gpu_load, other.gpu_load)
        && same(cpu, other.cpu) && same(gpu, other.gpu) && same(coolant, other.coolant)
        && pump_rpm / 10 == other.pump_rpm / 10 && fan_rpm / 10 == other.fan_rpm / 10
        && now.toString("yyyyMMddHHmm") == other.now.toString("yyyyMMddHHmm"));
}

QStringList Names()
{
    return(QStringList { "custom", "temps", "cpu", "gpu", "cooler", "clock" });
}

QString Title(const QString& face)
{
    if(face == "custom") return("My layout");
    if(face == "temps")  return("System temps");
    if(face == "cpu")    return("CPU");
    if(face == "gpu")    return("Graphics card");
    if(face == "cooler") return("Liquid and pump");
    if(face == "clock")  return("Clock");
    return(face);
}

QImage Render(const QString& face, QSize size, bool round, QColor accent, const Values& values)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    /* A round panel: everything inside the largest centred square */
    QRectF area(0, 0, size.width(), size.height());
    if(round)
    {
        double side = qMin(size.width(), size.height());
        area = QRectF((size.width() - side) / 2, (size.height() - side) / 2, side, side);
        QPainterPath circle;
        circle.addEllipse(area);
        p.setClipPath(circle);
        area.adjust(side * 0.08, side * 0.12, -side * 0.08, -side * 0.08);
    }

    Backdrop(p, QRectF(0, 0, size.width(), size.height()), accent);

    if(face == "cpu" || face == "gpu")
    {
        DrawOne(p, area, face == "cpu" ? Temperature("CPU", values.cpu, accent, values) : Temperature("GPU", values.gpu, accent, values));
    }
    else if(face == "cooler")
    {
        DrawCooler(p, area, accent, values);
    }
    else if(face == "clock")
    {
        DrawClock(p, area, accent, values);
    }
    else
    {
        DrawTemps(p, area, accent, values);
    }

    p.end();
    return(image);
}

/*---------------------------------------------------------*\
| The user's own layout                                     |
\*---------------------------------------------------------*/
namespace
{
    const QString   DASH = QString::fromUtf8("—");

    QString Percent(double load)
    {
        return(load < 0 ? DASH : QString::number(qRound(load)) + "%");
    }

    /* A reading, and the widest it gets: its box never moves as it changes */
    struct Metric
    {
        Reading     reading;
        QString     widest;
    };

    Metric MetricOf(const QString& kind, const QColor& accent, const Values& v)
    {
        const QString degrees = QString::fromUtf8(v.fahrenheit ? "188°" : "88°");

        if(kind == "cpu_load")  return(Metric { Reading { "CPU", Percent(v.cpu_load), v.cpu_load / 100.0, accent }, "100%" });
        if(kind == "gpu_load")  return(Metric { Reading { "GPU", Percent(v.gpu_load), v.gpu_load / 100.0, accent }, "100%" });
        if(kind == "cpu_temp")  return(Metric { Temperature("CPU", v.cpu, accent, v), degrees });
        if(kind == "gpu_temp")  return(Metric { Temperature("GPU", v.gpu, accent, v), degrees });
        if(kind == "coolant")   return(Metric { Liquid(accent, v), QString::fromUtf8(v.fahrenheit ? "188.8°" : "88.8°") });
        if(kind == "pump")      return(Metric { Reading { "PUMP", Rpm(v.pump_rpm), v.pump_rpm / 3600.0, accent }, "8,888" });
        return(Metric { Reading { "FAN", Rpm(v.fan_rpm), v.fan_rpm / 2400.0, accent }, "8,888" });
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
        return(widget.value("font").toString() == "clean" ? Body() : Display());
    }

    struct Line
    {
        QString     text;
        QFont       font;
    };

    Line LineOf(const QString& family, const QString& kind, const QString& text, double height, const Values& v)
    {
        const QDateTime now = v.now.isValid() ? v.now : QDateTime::currentDateTime();

        if(kind == "time") return(Line { now.toString(v.clock12 ? "h:mm AP" : "HH:mm").section(' ', 0, 0), Font(family, height * 0.95, QFont::Bold) });
        if(kind == "date") return(Line { QLocale(QLocale::English).toString(now.date(), "dddd d MMMM"), Font(Body(), height * 0.72, QFont::DemiBold) });
        return(Line { text.isEmpty() ? QString("Text") : text, Font(family, height * 0.78, QFont::DemiBold) });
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

        if(IsRow(kind))
        {
            const bool   cpu  = kind == "cpu";
            const double temp = cpu ? v.cpu : v.gpu;
            const QFont  big  = Font(family, h * 0.80, QFont::Bold);

            Text(p, QRectF(box.left(), box.top(), h * ROW_LABEL, h), !named.isEmpty() ? named : cpu ? "CPU" : "GPU", Font(Body(), h * 0.44, QFont::DemiBold), TEXT2, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, QRectF(box.left() + h * ROW_LABEL, box.top(), h * ROW_LOAD, h), Percent(cpu ? v.cpu_load : v.gpu_load), big, plain, Qt::AlignRight | Qt::AlignVCenter);
            Text(p, QRectF(box.right() - h * ROW_TEMP, box.top(), h * ROW_TEMP, h), Degrees(temp, v), big,
                 temp < 0 ? TEXT2 : TempColor(temp, chosen.isValid() ? chosen : accent, 70, 85), Qt::AlignRight | Qt::AlignVCenter);
            return;
        }

        if(kind == "time" || kind == "date" || kind == "text")
        {
            const Line line = LineOf(family, kind, named, h, v);
            Text(p, box, line.text, line.font, kind == "date" && !chosen.isValid() ? TEXT2 : plain);
            return;
        }

        const QString style  = widget.value("style").toString();
        Metric        metric = MetricOf(kind, chosen.isValid() ? chosen : accent, v);

        if(!named.isEmpty())
        {
            metric.reading.label = named;
        }

        if(style == "plain")
        {
            Text(p, box, metric.reading.text, Font(family, h * 0.95, QFont::Bold), plain);
            return;
        }

        if(style == "bar")
        {
            const QRectF words(box.left(), box.top(), box.width(), h * 0.62);
            const QRectF track(box.left(), box.top() + h * 0.74, box.width(), h * 0.22);
            QRectF       full = track;
            full.setWidth(qMax(track.height(), track.width() * qBound(0.0, metric.reading.share, 1.0)));

            Text(p, words, metric.reading.label, Font(Body(), h * 0.36, QFont::DemiBold), TEXT2, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, words, metric.reading.text, Font(family, h * 0.56, QFont::Bold), TEXT, Qt::AlignRight | Qt::AlignVCenter);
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

        if(style == "ring")
        {
            DrawOne(p, box, metric.reading);
            return;
        }

        Text(p, QRectF(box.left(), box.top(), box.width(), h * 0.24), metric.reading.label, Font(Body(), h * 0.19, QFont::DemiBold), TEXT2);
        Text(p, QRectF(box.left(), box.top() + h * 0.22, box.width(), h * 0.78), metric.reading.text, Font(family, h * 0.74, QFont::Bold), plain);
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

    if(IsRow(kind))
    {
        w = h * (ROW_LABEL + ROW_LOAD + ROW_TEMP);
    }
    else if(kind == "time" || kind == "date" || kind == "text")
    {
        const Line line = LineOf(family, kind, widget.value("text").toString(), h, values);
        w = QFontMetricsF(line.font).horizontalAdvance(kind == "time" ? QString("08:00") : line.text) + h * 0.1;
    }
    else if(widget.value("style").toString() == "bar")
    {
        w = h * 5.0;
    }
    else if(widget.value("style").toString() != "ring")
    {
        w = QFontMetricsF(Font(family, h * (widget.value("style").toString() == "plain" ? 0.95 : 0.74), QFont::Bold)).horizontalAdvance(MetricOf(kind, TEXT, values).widest) + h * 0.1;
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
    });
}

QVariantList Templates(QSize size)
{
    auto start = [](const char* title, const QVariantList& widgets, const char* back = "glow") { return(QVariantMap { { "title", title }, { "widgets", widgets }, { "back", back } }); };

    if(size.width() > 2 * size.height())        /* a bar on its side, like the Turzx */
    {
        return(QVariantList {
            start("GPU first", { Widget("gpu_load", 250, 500, 84), Widget("cpu", 730, 310, 32), Widget("gpu", 730, 690, 32) }),
            start("Rings",     { Widget("cpu_temp", 167, 500, 88, "ring"), Widget("gpu_temp", 500, 500, 88, "ring"), Widget("gpu_load", 833, 500, 88, "ring") }),
            start("Clock",     { Widget("time", 250, 420, 62), Widget("date", 250, 790, 14), Widget("cpu", 730, 310, 32), Widget("gpu", 730, 690, 32) }),
            start("Bars",      { Widget("cpu_load", 265, 300, 26, "bar"), Widget("cpu_temp", 265, 700, 26, "bar"), Widget("gpu_load", 735, 300, 26, "bar"), Widget("gpu_temp", 735, 700, 26, "bar") }),
            start("Dashboard", { Widget("time", 180, 420, 50), Widget("date", 180, 740, 12), Widget("cpu_load", 460, 500, 74, "ring"), Widget("gpu_load", 660, 500, 74, "ring"), Widget("gpu_temp", 860, 500, 74, "ring") }),
            start("Minimal",   { Widget("cpu_load", 250, 500, 60, "plain"), Widget("gpu_load", 750, 500, 60, "plain") }, "black"),
        });
    }
    if(size.height() > 2 * size.width())        /* standing up */
    {
        return(QVariantList {
            start("GPU first", { Widget("gpu_load", 500, 270, 50), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }),
            start("Rings",     { Widget("cpu_temp", 500, 180, 78, "ring"), Widget("gpu_temp", 500, 500, 78, "ring"), Widget("gpu_load", 500, 820, 78, "ring") }),
            start("Clock",     { Widget("time", 500, 230, 36), Widget("date", 500, 340, 8), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }),
            start("Bars",      { Widget("cpu_load", 500, 200, 17, "bar"), Widget("cpu_temp", 500, 400, 17, "bar"), Widget("gpu_load", 500, 600, 17, "bar"), Widget("gpu_temp", 500, 800, 17, "bar") }),
            start("Dashboard", { Widget("time", 500, 130, 36), Widget("date", 500, 215, 8), Widget("cpu_load", 500, 400, 66, "ring"), Widget("gpu_load", 500, 610, 66, "ring"), Widget("gpu_temp", 500, 820, 66, "ring") }),
            start("Minimal",   { Widget("cpu_load", 500, 350, 42, "plain"), Widget("gpu_load", 500, 650, 42, "plain") }, "black"),
        });
    }
    return(QVariantList {
        start("GPU first", { Widget("gpu_load", 500, 310, 46), Widget("cpu", 500, 680, 17), Widget("gpu", 500, 860, 17) }),
        start("Rings",     { Widget("cpu_temp", 270, 500, 60, "ring"), Widget("gpu_temp", 730, 500, 60, "ring") }),
        start("Clock",     { Widget("time", 500, 280, 36), Widget("date", 500, 500, 10), Widget("cpu", 500, 700, 15), Widget("gpu", 500, 860, 15) }),
        start("Bars",      { Widget("cpu_load", 500, 160, 17, "bar"), Widget("cpu_temp", 500, 387, 17, "bar"), Widget("gpu_load", 500, 613, 17, "bar"), Widget("gpu_temp", 500, 840, 17, "bar") }),
        start("Minimal",   { Widget("cpu_load", 500, 300, 36, "plain"), Widget("gpu_load", 500, 700, 36, "plain") }, "black"),
    });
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
        const QRectF  whole(0, 0, size.width(), size.height());
        const QString back = layout.value("back").toString();

        if(back == "black")
        {
            p.fillRect(whole, Qt::black);
        }
        else if(back == "colour")
        {
            QLinearGradient wash(whole.topLeft(), whole.bottomRight());
            wash.setColorAt(0.0, accent.darker(170));
            wash.setColorAt(1.0, accent.darker(520));
            p.fillRect(whole, wash);
        }
        else
        {
            Backdrop(p, whole, accent);
        }
    }

    for(const QJsonValue& widget : layout.value("widgets").toArray())
    {
        DrawWidget(p, widget.toObject(), size, accent, values);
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
