/*---------------------------------------------------------*\
| TrapShackScreenFaces.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreenFaces.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <cmath>
#include <cstring>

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
    | System: CPU and GPU rings, the coolant underneath     |
    \*-----------------------------------------------------*/
    void DrawTemps(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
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
    | One temperature as big as the screen allows           |
    \*-----------------------------------------------------*/
    void DrawOne(QPainter& p, const QRectF& area, const QColor& accent, const Values& v, const char* label, double celsius)
    {
        double  unit   = qMin(area.width(), area.height()) / 240.0;
        double  radius = 104 * unit;
        QPointF centre(area.center().x(), area.top() + area.height() / 2 + 8 * unit);

        Ring(p, centre, radius, 13 * unit, celsius < 0 ? 0 : celsius / 100.0, TempColor(celsius, accent, 70, 85));
        Text(p, QRectF(centre.x() - radius, centre.y() - 60 * unit, radius * 2, 100 * unit), Degrees(celsius, v),
             Font(Display(), (v.fahrenheit ? 72 : 86) * unit, QFont::Bold), TEXT);
        Text(p, QRectF(centre.x() - radius, centre.y() + 46 * unit, radius * 2, 30 * unit), label, Font(Body(), 22 * unit, QFont::DemiBold), TEXT2);
    }

    /*-----------------------------------------------------*\
    | Cooler: the coolant big, pump and fan speeds below    |
    \*-----------------------------------------------------*/
    void DrawCooler(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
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
    | Clock: the time big, the date and CPU under it        |
    \*-----------------------------------------------------*/
    void DrawClock(QPainter& p, const QRectF& area, const QColor& accent, const Values& v)
    {
        double unit = qMin(area.width() / 320.0, area.height() / 240.0);
        QDateTime now = v.now.isValid() ? v.now : QDateTime::currentDateTime();

        Text(p, QRectF(area.left(), area.top() + area.height() * 0.14, area.width(), area.height() * 0.44), now.toString(v.clock12 ? "h:mm AP" : "HH:mm").section(' ', 0, 0),
             Font(Display(), 84 * unit, QFont::Bold), TEXT);
        Text(p, QRectF(area.left(), area.top() + area.height() * 0.56, area.width(), area.height() * 0.12),
             QLocale(QLocale::English).toString(now.date(), "dddd d MMMM").toUpper(), Font(Body(), 13 * unit, QFont::DemiBold), TEXT2);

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
        && same(cpu, other.cpu) && same(gpu, other.gpu) && same(coolant, other.coolant)
        && pump_rpm / 10 == other.pump_rpm / 10 && fan_rpm / 10 == other.fan_rpm / 10
        && now.toString("yyyyMMddHHmm") == other.now.toString("yyyyMMddHHmm"));
}

QStringList Names()
{
    return(QStringList { "temps", "cpu", "gpu", "cooler", "clock" });
}

QString Title(const QString& face)
{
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
        DrawOne(p, area, accent, values, face == "cpu" ? "CPU" : "GPU", face == "cpu" ? values.cpu : values.gpu);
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
