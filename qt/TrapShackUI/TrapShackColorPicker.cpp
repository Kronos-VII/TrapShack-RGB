/*---------------------------------------------------------*\
| TrapShackColorPicker.cpp                                  |
|                                                           |
|   Modern colour picker: a saturation / brightness field   |
|   with a hue bar underneath                               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackColorPicker.h"
#include "TrapShackTheme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace
{
    const qreal FIELD_RADIUS    = 12.0;
    const qreal HUE_HEIGHT      = 14.0;
    const qreal GAP             = 16.0;
    const qreal HANDLE_RADIUS   = 9.0;

    qreal Clamp01(qreal v)
    {
        return(std::max<qreal>(0.0, (std::min<qreal>)(1.0, v)));
    }

    void DrawHandle(QPainter& painter, const QPointF& center, const QColor& fill)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 90));
        painter.drawEllipse(QPointF(center.x(), center.y() + 1.5), HANDLE_RADIUS + 1.5, HANDLE_RADIUS + 1.5);

        painter.setBrush(Qt::white);
        painter.drawEllipse(center, HANDLE_RADIUS, HANDLE_RADIUS);

        painter.setBrush(fill);
        painter.drawEllipse(center, HANDLE_RADIUS - 3.0, HANDLE_RADIUS - 3.0);
    }
}

TrapShackColorPicker::TrapShackColorPicker(QWidget* parent) : QWidget(parent)
{
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMinimumSize(200, 180);
}

QSize TrapShackColorPicker::sizeHint() const
{
    return(QSize(268, 238));
}

QColor TrapShackColorPicker::color() const
{
    return(QColor::fromHsvF(hue, saturation, value));
}

void TrapShackColorPicker::setColor(const QColor& new_color)
{
    QColor hsv = new_color.toHsv();

    /*-----------------------------------------------------*\
    | Greys have no hue: keep the current one so the hue    |
    | bar does not jump                                     |
    \*-----------------------------------------------------*/
    if(hsv.hsvHueF() >= 0.0)
    {
        hue = hsv.hsvHueF();
    }

    saturation = hsv.hsvSaturationF();
    value      = hsv.valueF();

    update();
}

QRectF TrapShackColorPicker::FieldRect() const
{
    QRectF area = QRectF(rect()).adjusted(HANDLE_RADIUS, HANDLE_RADIUS, -HANDLE_RADIUS, -HANDLE_RADIUS);
    area.setHeight(area.height() - HUE_HEIGHT - GAP);
    return(area);
}

QRectF TrapShackColorPicker::HueRect() const
{
    QRectF field = FieldRect();
    return(QRectF(field.left(), field.bottom() + GAP, field.width(), HUE_HEIGHT));
}

void TrapShackColorPicker::RebuildField()
{
    const qreal dpr  = devicePixelRatioF();
    QSize       size = (FieldRect().size() * dpr).toSize();

    if(size.isEmpty())
    {
        return;
    }

    if(field_image.size() == size && field_hue == hue)
    {
        return;
    }

    field_image = QImage(size, QImage::Format_RGB32);

    const int w = size.width();
    const int h = size.height();

    for(int y = 0; y < h; y++)
    {
        QRgb* line = reinterpret_cast<QRgb*>(field_image.scanLine(y));
        qreal v    = 1.0 - (qreal)y / (std::max)(1, h - 1);

        for(int x = 0; x < w; x++)
        {
            qreal s = (qreal)x / (std::max)(1, w - 1);
            line[x] = QColor::fromHsvF(hue, s, v).rgb();
        }
    }

    field_image.setDevicePixelRatio(dpr);
    field_hue = hue;
}

void TrapShackColorPicker::RebuildHue()
{
    const qreal dpr  = devicePixelRatioF();
    QSize       size = (HueRect().size() * dpr).toSize();

    if(size.isEmpty() || hue_image.size() == size)
    {
        return;
    }

    hue_image = QImage(size, QImage::Format_RGB32);

    for(int x = 0; x < size.width(); x++)
    {
        QRgb c = QColor::fromHsvF(std::min<qreal>(0.9999, (qreal)x / (std::max)(1, size.width() - 1)), 1.0, 1.0).rgb();
        for(int y = 0; y < size.height(); y++)
        {
            reinterpret_cast<QRgb*>(hue_image.scanLine(y))[x] = c;
        }
    }

    hue_image.setDevicePixelRatio(dpr);
}

void TrapShackColorPicker::paintEvent(QPaintEvent* /*event*/)
{
    RebuildField();
    RebuildHue();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF field = FieldRect();
    const QRectF bar   = HueRect();

    /*-----------------------------------------------------*\
    | Saturation / brightness field                         |
    \*-----------------------------------------------------*/
    QPainterPath field_path;
    field_path.addRoundedRect(field, FIELD_RADIUS, FIELD_RADIUS);

    painter.save();
    painter.setClipPath(field_path);
    painter.drawImage(field, field_image);
    painter.restore();

    painter.setPen(QPen(QColor(255, 255, 255, 18), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(field_path);

    /*-----------------------------------------------------*\
    | Hue bar                                               |
    \*-----------------------------------------------------*/
    QPainterPath bar_path;
    bar_path.addRoundedRect(bar, bar.height() / 2.0, bar.height() / 2.0);

    painter.save();
    painter.setClipPath(bar_path);
    painter.drawImage(bar, hue_image);
    painter.restore();

    /*-----------------------------------------------------*\
    | Handles                                               |
    \*-----------------------------------------------------*/
    QPointF field_handle(field.left() + saturation * field.width(),
                         field.top()  + (1.0 - value) * field.height());
    DrawHandle(painter, field_handle, color());

    QPointF hue_handle(bar.left() + hue * bar.width(), bar.center().y());
    DrawHandle(painter, hue_handle, QColor::fromHsvF(hue, 1.0, 1.0));
}

void TrapShackColorPicker::HandleDrag(const QPointF& pos)
{
    if(drag == DRAG_FIELD)
    {
        const QRectF field = FieldRect();
        saturation = Clamp01((pos.x() - field.left()) / field.width());
        value      = 1.0 - Clamp01((pos.y() - field.top()) / field.height());
    }
    else if(drag == DRAG_HUE)
    {
        const QRectF bar = HueRect();
        hue = (std::min<qreal>)(0.9999, Clamp01((pos.x() - bar.left()) / bar.width()));
    }
    else
    {
        return;
    }

    update();
    emit colorChanged(color());
}

void TrapShackColorPicker::mousePressEvent(QMouseEvent* event)
{
    if(event->button() != Qt::LeftButton)
    {
        return;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QPointF pos = event->position();
#else
    QPointF pos = event->localPos();
#endif

    QRectF hue_hit = HueRect().adjusted(-HANDLE_RADIUS, -GAP / 2.0, HANDLE_RADIUS, HANDLE_RADIUS);

    if(hue_hit.contains(pos))
    {
        drag = DRAG_HUE;
    }
    else if(FieldRect().adjusted(-HANDLE_RADIUS, -HANDLE_RADIUS, HANDLE_RADIUS, GAP / 2.0).contains(pos))
    {
        drag = DRAG_FIELD;
    }

    HandleDrag(pos);
}

void TrapShackColorPicker::mouseMoveEvent(QMouseEvent* event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    HandleDrag(event->position());
#else
    HandleDrag(event->localPos());
#endif
}

void TrapShackColorPicker::mouseReleaseEvent(QMouseEvent* /*event*/)
{
    drag = DRAG_NONE;
}

void TrapShackColorPicker::resizeEvent(QResizeEvent* event)
{
    field_image = QImage();
    hue_image   = QImage();
    QWidget::resizeEvent(event);
}
