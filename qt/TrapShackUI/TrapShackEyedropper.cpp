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

#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <algorithm>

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
    setAttribute(Qt::WA_OpaquePaintEvent);
}

QColor TrapShackEyedropper::Still::At(const QPointF& place) const
{
    const int x = std::clamp((int)(place.x() * picture.width() / std::max(1, width())), 0, picture.width() - 1);
    const int y = std::clamp((int)(place.y() * picture.height() / std::max(1, height())), 0, picture.height() - 1);
    return(picture.pixelColor(x, y));
}

void TrapShackEyedropper::Still::paintEvent(QPaintEvent*)
{
    QPainter(this).drawImage(rect(), picture);
}

void TrapShackEyedropper::Still::mousePressEvent(QMouseEvent* event)
{
    owner->Finish(event->button() == Qt::LeftButton ? At(event->position()) : QColor());
}

void TrapShackEyedropper::Still::keyPressEvent(QKeyEvent* event)
{
    if(event->key() == Qt::Key_Escape) owner->Finish(QColor());
}
