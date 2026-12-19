/*---------------------------------------------------------*\
| TrapShackScreenFaces.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreenFaces.h"
#include "TrapShackLogo.h"

#include <QCache>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QLocale>
#include <QMutex>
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
    void Waves(QPainter& p, const QSizeF& size, const QColor& accent, double strength)
    {
        const double w = size.width(), h = size.height();

        QLinearGradient floor(QPointF(0, h), QPointF(0, h * 0.25));
        QColor          red = accent;
        red.setAlphaF((float)(0.30 * strength));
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

            const double own = strength * (i % 3 == 0 ? 1.0 : 0.45);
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
        if(back == "wave")
        {
            p.save();
            if(area.height() > 2 * area.width())        /* standing up: along its length */
            {
                p.translate(area.width(), 0);
                p.rotate(90);
                Waves(p, QSizeF(area.height(), area.width()), accent, 1.0);
            }
            else
            {
                Waves(p, area.size(), accent, area.width() > 2 * area.height() ? 1.0 : 0.25);
            }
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

    Reading Temperature(const char* label, double celsius, const QColor& accent, const Values& v)
    {
        return(Reading { label, Degrees(celsius, v), celsius < 0 ? 0 : celsius / 100.0, TempColor(celsius, accent, 70, 85), Unit(v) });
    }

    /* The liquid from 20 C to 50 C */
    Reading Liquid(const QColor& accent, const Values& v)
    {
        return(Reading { "LIQUID", Degrees(v.coolant, v, true), v.coolant < 0 ? 0 : qBound(0.04, (v.coolant - 20.0) / 30.0, 1.0), TempColor(v.coolant, accent, 38, 45), Unit(v) });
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
        const double        x    = (flags & Qt::AlignRight) ? box.right() - wide : box.center().x() - wide / 2;
        const double        y    = box.center().y() + big.capHeight() / 2;

        p.setPen(color);
        p.setFont(font);
        p.drawText(QPointF(x, y), number);
        p.setFont(Font(Body(), pixels * 0.52, QFont::Normal));
        p.drawText(QPointF(x + big.horizontalAdvance(number) + pixels * 0.12, y), reading.unit);
    }

    void DrawBig(QPainter& p, const QRectF& area, const Reading& reading)
    {
        const double unit = qMin(area.width() / 260.0, area.height() / 200.0);
        const double y    = area.center().y();

        Text(p, QRectF(area.left(), y - 74 * unit, area.width(), 40 * unit), reading.label, Font(Body(), 30 * unit, QFont::Medium), TEXT);
        DrawNumber(p, QRectF(area.left(), y - 34 * unit, area.width(), 110 * unit), Body(), 96 * unit, reading, reading.color);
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
            DrawBig(p, Part(area, (int)i, (int)readings.size()), readings[i]);
        }
    }

    /* Rows one under the other; on a bar on its side, two columns of them */
    std::vector<QRectF> Rows(const QRectF& area, int count)
    {
        const bool          split = area.width() > 2 * area.height() && count > 2;
        const int           lines = split ? (count + 1) / 2 : count;
        const double        edge  = area.width() * (split ? 0.03 : 0.09);
        const double        tall  = qMin(area.height() * 0.86 / lines, area.width() * (split ? 0.15 : 0.30));
        std::vector<QRectF> rows;

        for(int i = 0; i < count; i++)
        {
            const QRectF column = split ? QRectF(area.left() + area.width() / 2 * (i / lines), area.top(), area.width() / 2, area.height()) : area;
            rows.push_back(QRectF(column.left() + edge, column.center().y() + (i % lines - lines / 2.0) * tall, column.width() - edge * 2, tall));
        }
        return(rows);
    }

    /*-----------------------------------------------------*\
    | Dual Temp: the CPU and GPU, and the liquid if there   |
    | is any                                                |
    \*-----------------------------------------------------*/
    void DrawTemps(QPainter& p, const QRectF& area, const Values& v)
    {
        std::vector<Reading> readings { Temperature("CPU", v.cpu, TEXT, v), Temperature("GPU", v.gpu, TEXT, v) };
        if(v.coolant >= 0)
        {
            readings.push_back(Liquid(TEXT, v));
        }
        if(IsBar(area))
        {
            DrawReadings(p, area, readings);
            return;
        }

        const std::vector<QRectF> rows = Rows(area, (int)readings.size());
        for(size_t i = 0; i < rows.size(); i++)
        {
            Text(p, rows[i], readings[i].label, Font(Body(), rows[i].height() * 0.34, QFont::Medium), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            DrawNumber(p, rows[i], Body(), rows[i].height() * 0.62, readings[i], readings[i].color, Qt::AlignRight | Qt::AlignVCenter);
        }
    }

    /*-----------------------------------------------------*\
    | System: how hard everything works, as bars. What      |
    | nothing reads is left out                             |
    \*-----------------------------------------------------*/
    void DrawSystem(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
        std::vector<Reading> readings { Reading { "CPU", Percent(v.cpu_load), v.cpu_load / 100.0, accent, "" }, Reading { "GPU", Percent(v.gpu_load), v.gpu_load / 100.0, accent, "" } };
        if(v.coolant >= 0)  readings.push_back(Liquid(accent, v));
        /* Bars run to 3,600 and 2,400 rpm: about what these pumps and fans reach */
        if(v.pump_rpm >= 0) readings.push_back(Reading { "PUMP", Rpm(v.pump_rpm), v.pump_rpm / 3600.0, accent, "" });
        if(v.fan_rpm >= 0)  readings.push_back(Reading { "FAN", Rpm(v.fan_rpm), v.fan_rpm / 2400.0, accent, "" });

        const std::vector<QRectF> rows = Rows(area, (int)readings.size());
        for(size_t i = 0; i < rows.size(); i++)
        {
            const QRectF& row  = rows[i];
            const double  text = qMin(row.height() * 0.40, row.width() * 0.075);
            const QRectF  track(row.left() + row.width() * 0.30, row.center().y() - text * 0.28, row.width() * 0.42, text * 0.56);
            QRectF        full = track;
            full.setWidth(qMax(track.height(), track.width() * qBound(0.0, readings[i].share, 1.0)));

            Text(p, row, readings[i].label, Font(Body(), text, QFont::Medium), TEXT, Qt::AlignLeft | Qt::AlignVCenter);
            Text(p, row, readings[i].text, Font(Body(), text, QFont::DemiBold), TEXT, Qt::AlignRight | Qt::AlignVCenter);
            p.setPen(Qt::NoPen);
            p.setBrush(TRACK);
            p.drawRoundedRect(track, 2, 2);
            if(readings[i].share > 0)
            {
                p.setBrush(readings[i].color);
                p.drawRoundedRect(full, 2, 2);
            }
        }
    }

    /*-----------------------------------------------------*\
    | Clock: the time big with the date under it. On a bar  |
    | the temperatures sit next to it                       |
    \*-----------------------------------------------------*/
    void DrawClock(QPainter& p, const QRectF& whole, const Values& v)
    {
        const bool      bar  = IsBar(whole);
        const QRectF    area = bar ? Part(whole, 0, 2) : whole;
        const double    unit = qMin(area.width() / 320.0, area.height() / 200.0);
        const double    y    = area.center().y();
        const QDateTime now  = v.now.isValid() ? v.now : QDateTime::currentDateTime();

        Text(p, QRectF(area.left(), y - 72 * unit, area.width(), 100 * unit), now.toString(v.clock12 ? "h:mm AP" : "HH:mm").section(' ', 0, 0), Font(Body(), 96 * unit, QFont::DemiBold), TEXT);
        Text(p, QRectF(area.left(), y + 40 * unit, area.width(), 30 * unit), QLocale(QLocale::English).toString(now.date(), "dddd d MMMM"), Font(Body(), 19 * unit, QFont::Medium), TEXT2);

        if(bar)
        {
            DrawReadings(p, Part(whole, 1, 2), { Temperature("CPU", v.cpu, TEXT, v), Temperature("GPU", v.gpu, TEXT, v) });
        }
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

QStringList Names()
{
    return(QStringList { "custom", "logo", "cpu", "temps", "cooler", "clock", "gpu" });
}

QString Title(const QString& face)
{
    if(face == "custom") return("My layout");
    if(face == "logo")   return("TrapShack");
    if(face == "temps")  return("Dual Temp");
    if(face == "cpu")    return("CPU Temp");
    if(face == "gpu")    return("GPU Temp");
    if(face == "cooler") return("System");
    if(face == "clock")  return("Clock");
    return(face);
}

QImage Render(const QString& face, QSize size, bool round, QColor accent, const Values& values)
{
    if(face == "logo")
    {
        QJsonObject layout = QJsonObject::fromVariantMap(Templates(size).first().toMap());
        layout["back"]     = values.back;
        return(RenderLayout(layout, size, round, accent, values, false));
    }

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

    Backdrop(p, size, accent, values.back);

    if(face == "cpu" || face == "gpu")
    {
        DrawBig(p, area, face == "cpu" ? Temperature("CPU", values.cpu, TEXT, values) : Temperature("GPU", values.gpu, TEXT, values));
    }
    else if(face == "cooler")
    {
        DrawSystem(p, area, accent, values);
    }
    else if(face == "clock")
    {
        DrawClock(p, area, values);
    }
    else
    {
        DrawTemps(p, area, values);
    }

    p.end();
    return(image);
}

/*---------------------------------------------------------*\
| The user's own layout                                     |
\*---------------------------------------------------------*/
namespace
{
    /* A reading, and the widest it gets: its box never moves as it changes */
    struct Metric
    {
        Reading     reading;
        QString     widest;
    };

    Metric MetricOf(const QString& kind, const QColor& accent, const Values& v)
    {
        const QString degrees = QString::fromUtf8(v.fahrenheit ? "188°" : "88°");

        if(kind == "cpu_load")  return(Metric { Reading { "CPU", Percent(v.cpu_load), v.cpu_load / 100.0, accent, "" }, "100%" });
        if(kind == "gpu_load")  return(Metric { Reading { "GPU", Percent(v.gpu_load), v.gpu_load / 100.0, accent, "" }, "100%" });
        if(kind == "cpu_temp")  return(Metric { Temperature("CPU", v.cpu, accent, v), degrees });
        if(kind == "gpu_temp")  return(Metric { Temperature("GPU", v.gpu, accent, v), degrees });
        if(kind == "coolant")   return(Metric { Liquid(accent, v), QString::fromUtf8(v.fahrenheit ? "188.8°" : "88.8°") });
        if(kind == "pump")      return(Metric { Reading { "PUMP", Rpm(v.pump_rpm), v.pump_rpm / 3600.0, accent, "" }, "8,888" });
        return(Metric { Reading { "FAN", Rpm(v.fan_rpm), v.fan_rpm / 2400.0, accent, "" }, "8,888" });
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

        if(kind == "logo")
        {
            TrapShackLogoItem::Draw(&p, box, TrapShackLogoItem::Ring, chosen.isValid() ? chosen : accent);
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
            DrawNumber(p, box, family, h * 0.95, metric.reading, plain);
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

        Text(p, QRectF(box.left(), box.top(), box.width(), h * 0.24), metric.reading.label, Font(Body(), h * 0.21, QFont::Medium), TEXT);
        DrawNumber(p, QRectF(box.left(), box.top() + h * 0.26, box.width(), h * 0.74), family, h * 0.70, metric.reading, plain);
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
    else if(IsRow(kind))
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
        const Metric metric = MetricOf(kind, TEXT, values);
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
    });
}

QVariantList Templates(QSize size)
{
    auto start = [](const char* title, const QVariantList& widgets, const char* back = "wave") { return(QVariantMap { { "title", title }, { "widgets", widgets }, { "back", back } }); };

    if(size.width() > 2 * size.height())        /* a bar on its side, like the Turzx */
    {
        return(QVariantList {
            start("TrapShack", { Widget("cpu_temp", 190, 500, 62), Widget("logo", 500, 500, 78), Widget("gpu_temp", 810, 500, 62) }),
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
            start("TrapShack", { Widget("cpu_temp", 500, 200, 46), Widget("logo", 500, 500, 72), Widget("gpu_temp", 500, 800, 46) }),
            start("GPU first", { Widget("gpu_load", 500, 270, 50), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }),
            start("Rings",     { Widget("cpu_temp", 500, 180, 78, "ring"), Widget("gpu_temp", 500, 500, 78, "ring"), Widget("gpu_load", 500, 820, 78, "ring") }),
            start("Clock",     { Widget("time", 500, 230, 36), Widget("date", 500, 340, 8), Widget("cpu", 500, 590, 18), Widget("gpu", 500, 700, 18) }),
            start("Bars",      { Widget("cpu_load", 500, 200, 17, "bar"), Widget("cpu_temp", 500, 400, 17, "bar"), Widget("gpu_load", 500, 600, 17, "bar"), Widget("gpu_temp", 500, 800, 17, "bar") }),
            start("Dashboard", { Widget("time", 500, 130, 36), Widget("date", 500, 215, 8), Widget("cpu_load", 500, 400, 66, "ring"), Widget("gpu_load", 500, 610, 66, "ring"), Widget("gpu_temp", 500, 820, 66, "ring") }),
            start("Minimal",   { Widget("cpu_load", 500, 350, 42, "plain"), Widget("gpu_load", 500, 650, 42, "plain") }, "black"),
        });
    }
    return(QVariantList {
        start("TrapShack", { Widget("logo", 500, 330, 50), Widget("cpu_temp", 500, 780, 34) }),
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
        Backdrop(p, size, accent, layout.value("back").toString());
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
