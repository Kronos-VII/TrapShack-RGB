/*---------------------------------------------------------*\
| TrapShackFanCurve.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFanCurve.h"
#include "TrapShackTheme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QLinearGradient>

namespace
{
    constexpr double TEMP_MIN   = 20.0;
    constexpr double TEMP_MAX   = 100.0;
    constexpr double HIT_RADIUS = 12.0;
}

TrapShackFanCurve::TrapShackFanCurve(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::ArrowCursor);
}

QSize TrapShackFanCurve::sizeHint() const
{
    return(QSize(520, 220));
}

QSize TrapShackFanCurve::minimumSizeHint() const
{
    return(QSize(300, 220));
}

void TrapShackFanCurve::SetPoints(const QVector<QPointF>& new_points)
{
    if(drag_index >= 0)
    {
        return;
    }

    points = new_points;
    update();
}

void TrapShackFanCurve::SetLive(double temperature, double percent)
{
    if((temperature == live_temp) && (percent == live_percent))
    {
        return;
    }

    live_temp    = temperature;
    live_percent = percent;
    update();
}

QRectF TrapShackFanCurve::Plot() const
{
    return(QRectF(42.0, 12.0, width() - 58.0, height() - 40.0));
}

QPointF TrapShackFanCurve::ToScreen(const QPointF& value) const
{
    QRectF plot = Plot();

    return(QPointF(plot.left() + (value.x() - TEMP_MIN) / (TEMP_MAX - TEMP_MIN) * plot.width(),
                   plot.bottom() - value.y() / 100.0 * plot.height()));
}

QPointF TrapShackFanCurve::ToValue(const QPointF& screen) const
{
    QRectF plot = Plot();

    return(QPointF(TEMP_MIN + (screen.x() - plot.left()) / plot.width() * (TEMP_MAX - TEMP_MIN),
                   (plot.bottom() - screen.y()) / plot.height() * 100.0));
}

void TrapShackFanCurve::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QRectF  plot    = Plot();
    QColor  accent  = TrapShackTheme::Get()->Accent();
    QFont   small   = TrapShackTheme::UiFont(8.0);

    /*-----------------------------------------------------*\
    | Grid and labels                                       |
    \*-----------------------------------------------------*/
    painter.setFont(small);

    for(int pct = 0; pct <= 100; pct += 25)
    {
        QPointF a = ToScreen(QPointF(TEMP_MIN, pct));
        painter.setPen(QPen(QColor(0x22, 0x22, 0x29), 1.0));
        painter.drawLine(QPointF(plot.left(), a.y()), QPointF(plot.right(), a.y()));
        painter.setPen(TrapShackTheme::TextMuted());
        painter.drawText(QRectF(0.0, a.y() - 8.0, plot.left() - 8.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, QString("%1%").arg(pct));
    }

    for(int temp = 20; temp <= 100; temp += 20)
    {
        QPointF a = ToScreen(QPointF(temp, 0));
        painter.setPen(QPen(QColor(0x1C, 0x1C, 0x22), 1.0));
        painter.drawLine(QPointF(a.x(), plot.top()), QPointF(a.x(), plot.bottom()));
        painter.setPen(TrapShackTheme::TextMuted());
        painter.drawText(QRectF(a.x() - 20.0, plot.bottom() + 6.0, 40.0, 16.0), Qt::AlignCenter, QString("%1°").arg(temp));
    }

    if(points.size() < 2)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Curve: flat before the first point and after the last |
    \*-----------------------------------------------------*/
    QPainterPath line;
    line.moveTo(ToScreen(QPointF(TEMP_MIN, points.first().y())));

    for(const QPointF& point : points)
    {
        line.lineTo(ToScreen(point));
    }

    line.lineTo(ToScreen(QPointF(TEMP_MAX, points.last().y())));

    QPainterPath area = line;
    area.lineTo(ToScreen(QPointF(TEMP_MAX, 0)));
    area.lineTo(ToScreen(QPointF(TEMP_MIN, 0)));
    area.closeSubpath();

    QLinearGradient fill(plot.topLeft(), plot.bottomLeft());
    QColor top = accent;    top.setAlpha(70);
    QColor bottom = accent; bottom.setAlpha(6);
    fill.setColorAt(0.0, top);
    fill.setColorAt(1.0, bottom);

    painter.setPen(Qt::NoPen);
    painter.fillPath(area, fill);

    painter.setPen(QPen(accent, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(line);

    /*-----------------------------------------------------*\
    | Where the fan is right now                            |
    \*-----------------------------------------------------*/
    if((live_temp >= TEMP_MIN) && (live_percent >= 0.0))
    {
        QPointF now = ToScreen(QPointF(qBound(TEMP_MIN, live_temp, TEMP_MAX), qBound(0.0, live_percent, 100.0)));

        painter.setPen(QPen(QColor(255, 255, 255, 60), 1.0, Qt::DashLine));
        painter.drawLine(QPointF(now.x(), plot.top()), QPointF(now.x(), plot.bottom()));

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255));
        painter.drawEllipse(now, 4.0, 4.0);
    }

    /*-----------------------------------------------------*\
    | Handles                                               |
    \*-----------------------------------------------------*/
    for(int i = 0; i < points.size(); i++)
    {
        QPointF centre = ToScreen(points[i]);
        bool    active = (i == drag_index) || (i == hover_index);

        painter.setPen(QPen(accent, 2.0));
        painter.setBrush(active ? accent : TrapShackTheme::Window());
        painter.drawEllipse(centre, active ? 7.0 : 6.0, active ? 7.0 : 6.0);

        if(active)
        {
            QString label = QString("%1°  ·  %2%").arg(qRound(points[i].x())).arg(qRound(points[i].y()));
            QRectF  tip(centre.x() - 44.0, centre.y() - 32.0, 88.0, 20.0);

            painter.setPen(Qt::NoPen);
            painter.setBrush(TrapShackTheme::SurfaceRaised());
            painter.drawRoundedRect(tip, 6.0, 6.0);
            painter.setPen(TrapShackTheme::TextPrimary());
            painter.drawText(tip, Qt::AlignCenter, label);
        }
    }
}

void TrapShackFanCurve::mousePressEvent(QMouseEvent* event)
{
    QPointF position = event->pos();

    for(int i = 0; i < points.size(); i++)
    {
        QPointF d = ToScreen(points[i]) - position;

        if((d.x() * d.x() + d.y() * d.y()) <= HIT_RADIUS * HIT_RADIUS)
        {
            drag_index = i;
            update();
            return;
        }
    }

    QWidget::mousePressEvent(event);
}

void TrapShackFanCurve::mouseMoveEvent(QMouseEvent* event)
{
    QPointF position = event->pos();

    if(drag_index >= 0)
    {
        QPointF value = ToValue(position);

        /*-------------------------------------------------*\
        | Keep points in order and the curve rising: a      |
        | hotter point never runs the fan slower            |
        \*-------------------------------------------------*/
        double low_t  = (drag_index > 0) ? points[drag_index - 1].x() + 1.0 : TEMP_MIN;
        double high_t = (drag_index < points.size() - 1) ? points[drag_index + 1].x() - 1.0 : TEMP_MAX;
        double low_p  = (drag_index > 0) ? points[drag_index - 1].y() : 0.0;
        double high_p = (drag_index < points.size() - 1) ? points[drag_index + 1].y() : 100.0;

        points[drag_index] = QPointF(qRound(qBound(low_t, value.x(), high_t)), qRound(qBound(low_p, value.y(), high_p)));
        update();
        return;
    }

    int hover = -1;

    for(int i = 0; i < points.size(); i++)
    {
        QPointF d = ToScreen(points[i]) - position;

        if((d.x() * d.x() + d.y() * d.y()) <= HIT_RADIUS * HIT_RADIUS)
        {
            hover = i;
        }
    }

    if(hover != hover_index)
    {
        hover_index = hover;
        setCursor((hover >= 0) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        update();
    }
}

void TrapShackFanCurve::mouseReleaseEvent(QMouseEvent* event)
{
    if(drag_index >= 0)
    {
        drag_index = -1;
        update();
        emit curveEdited(points);
        return;
    }

    QWidget::mouseReleaseEvent(event);
}
