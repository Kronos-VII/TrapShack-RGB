/*---------------------------------------------------------*\
| TrapShackPcScene.h                                        |
|                                                           |
|   The Home page PC: a dual-glass showcase case, rendered  |
|   offline (pcrender/) with its lights in layers, and      |
|   lit here in your real lighting effect by adding the     |
|   layers up in its colours. It only redraws while the     |
|   effect moves and the PC is on screen.                   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "TrapShackPcCompose.h"

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QTimer>

class TrapShackPcSceneItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(int    effect     MEMBER effect     NOTIFY Changed)
    Q_PROPERTY(QColor color      MEMBER color      NOTIFY Changed)
    Q_PROPERTY(int    brightness MEMBER brightness NOTIFY Changed)
    Q_PROPERTY(int    speed      MEMBER speed      NOTIFY Changed)
    Q_PROPERTY(int    cpuTemp    MEMBER cpu_temp   NOTIFY Changed)
    Q_PROPERTY(bool   animate    MEMBER animate    NOTIFY Changed)
    Q_PROPERTY(QColor ground     MEMBER ground     NOTIFY Changed)

public:
    explicit TrapShackPcSceneItem(QQuickItem* parent = nullptr);

    void                paint(QPainter* painter) override;

signals:
    void                Changed();

private:
    void                UpdateTimer();
    void                Prepare(int width, int height);

    int                 effect      = 0;
    QColor              color       = QColor(255, 0, 0);
    int                 brightness  = 100;
    int                 speed       = 50;
    int                 cpu_temp    = 0;
    bool                animate     = true;
    QColor              ground      = QColor(6, 6, 6);

    QTimer              timer;
    TrapShackPcCompose::Layers layers;  /* the render at the size it is shown */
    QImage              frame;
    QPointF             pump;           /* the pump's screen, in the render's pixels */
    double              pump_radius = 0.0;
    double              render_scale = 1.0;
};
