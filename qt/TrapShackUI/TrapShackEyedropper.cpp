/*---------------------------------------------------------*\
| TrapShackEyedropper.cpp                                   |
|                                                           |
|   Nothing is read until the button is pressed, and nothing|
|   is kept once a colour is picked                         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackEyedropper.h"

#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QScreen>
#include <algorithm>
#include "TrapShackTheme.h"

namespace
{
    const int GLASS  = 143;     /* across, with its edge */
    const int LABEL  = 36;      /* the color code under it */
    const int AWAY   = 22;      /* from the mouse */
    const int PIXELS = 13;      /* across it: an odd number, so one is in the middle */
}

void TrapShackEyedropper::Start()
{
    if(!stills.isEmpty()) return;

    for(QScreen* screen : QGuiApplication::screens())
    {
        const QImage picture = screen->grabWindow(0).toImage();
        if(picture.isNull()) continue;
        Still* still = new Still(this, picture);
        still->setGeometry(screen->geometry());
        stills << still;
    }
    for(QWidget* still : stills) still->show();
    if(!stills.isEmpty())
    {
        stills.first()->activateWindow();
        stills.first()->setFocus();
    }
}

void TrapShackEyedropper::Finish(const QColor& color)
{
    for(QWidget* still : stills)
    {
        still->hide();
        still->deleteLater();
    }
    stills.clear();
    if(color.isValid()) emit Picked(color);
}

TrapShackEyedropper::Still::Still(TrapShackEyedropper* owner, const QImage& picture)
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint), owner(owner), picture(picture)
{
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

QPoint TrapShackEyedropper::Still::PixelAt(const QPointF& place) const
{
    const int x = std::clamp((int)(place.x() * picture.width() / std::max(1, width())), 0, picture.width() - 1);
    const int y = std::clamp((int)(place.y() * picture.height() / std::max(1, height())), 0, picture.height() - 1);
    return(QPoint(x, y));
}

QColor TrapShackEyedropper::Still::At(const QPointF& place) const
{
    return(picture.pixelColor(PixelAt(place)));
}

/* Beside the mouse, on the side with the room for it */
QRect TrapShackEyedropper::Still::Glass() const
{
    const QSize size(GLASS, GLASS + LABEL);
    const int   x = mouse.x() + AWAY + size.width()  > width()  ? mouse.x() - AWAY - size.width()  : mouse.x() + AWAY;
    const int   y = mouse.y() + AWAY + size.height() > height() ? mouse.y() - AWAY - size.height() : mouse.y() + AWAY;
    return(QRect(QPoint(x, y), size));
}

void TrapShackEyedropper::Still::MoveTo(const QPoint& place)
{
    update(Glass().adjusted(-2, -2, 2, 2));
    mouse = place;
    update(Glass().adjusted(-2, -2, 2, 2));
}

void TrapShackEyedropper::Still::showEvent(QShowEvent*)
{
    const QPoint place = mapFromGlobal(QCursor::pos());
    if(rect().contains(place)) MoveTo(place);
}

void TrapShackEyedropper::Still::mouseMoveEvent(QMouseEvent* event)
{
    MoveTo(event->position().toPoint());
}

void TrapShackEyedropper::Still::leaveEvent(QEvent*)
{
    MoveTo(QPoint(-1, -1));
}

void TrapShackEyedropper::Still::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.drawImage(rect(), picture);
    if(mouse.x() < 0) return;

    painter.setRenderHint(QPainter::Antialiasing);
    const QRect  glass = Glass();
    const QRectF round = QRectF(glass.left(), glass.top(), GLASS, GLASS).adjusted(2, 2, -2, -2);
    const QPoint pixel = PixelAt(mouse);
    const QColor color = picture.pixelColor(pixel);
    const qreal  dot   = round.width() / PIXELS;

    QPainterPath circle;
    circle.addEllipse(round);
    painter.save();
    painter.setClipPath(circle);
    painter.fillRect(round, Qt::black);
    painter.drawImage(round, picture.copy(pixel.x() - PIXELS / 2, pixel.y() - PIXELS / 2, PIXELS, PIXELS));
    painter.restore();

    /* The very pixel, then the glass in its color */
    const QRectF middle(round.center() - QPointF(dot / 2, dot / 2), QSizeF(dot, dot));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::black, 3));
    painter.drawRect(middle);
    painter.setPen(QPen(Qt::white, 1));
    painter.drawRect(middle);
    painter.setPen(QPen(Qt::white, 4));
    painter.drawEllipse(round);
    painter.setPen(QPen(color, 2));
    painter.drawEllipse(round);

    const QRectF label(glass.left() + 22, glass.top() + GLASS + 6, GLASS - 44, LABEL - 8);
    painter.setPen(QPen(QColor(0x3A, 0x3A, 0x44), 1));
    painter.setBrush(QColor(0x0C, 0x0C, 0x10));
    painter.drawRoundedRect(label, 6, 6);
    painter.setPen(Qt::white);
    painter.setFont(TrapShackTheme::UiFont(10.5, 600));
    painter.drawText(label, Qt::AlignCenter, color.name().toUpper());
}

void TrapShackEyedropper::Still::mousePressEvent(QMouseEvent* event)
{
    owner->Finish(event->button() == Qt::LeftButton ? At(event->position()) : QColor());
}

void TrapShackEyedropper::Still::keyPressEvent(QKeyEvent* event)
{
    if(event->key() == Qt::Key_Escape) owner->Finish(QColor());
}
