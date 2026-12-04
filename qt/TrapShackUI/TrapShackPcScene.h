/*---------------------------------------------------------*\
| TrapShackPcScene.h                                        |
|                                                           |
|   The Home page PC: a dual-glass showcase case drawn in   |
|   3D (ten RGB fans, AIO pump, RAM, graphics card, light   |
|   strips), lit by your real lighting effect, with the     |
|   light blooming and spilling onto the desk and wall.     |
|   Drawn with QPainter, so it looks the same on the        |
|   graphics card or in software, and it only animates      |
|   while it's on screen.                                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QTimer>

class TrapShackPcSceneItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(qreal  rpm        MEMBER rpm        NOTIFY Changed)
    Q_PROPERTY(int    cpuTemp    MEMBER cpu_temp   NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)

public:
    explicit TrapShackPcSceneItem(QQuickItem* parent = nullptr);

    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                UpdateTimer();

    int                 effect      = 0;
    QColor              color       = QColor(255, 0, 0);
    int                 brightness  = 100;
    int                 speed       = 50;
    qreal               rpm         = 0;
    int                 cpu_temp    = 0;
    bool                animate     = true;

    QTimer              timer;
    double              spin        = 0.0;
    double              last_time   = -1.0;
    QImage              glow;
    QImage              glow_small;
};
