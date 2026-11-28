/*---------------------------------------------------------*\
| TrapShackFanCurve.h                                       |
|                                                           |
|   Fan curve editor: temperature across, fan speed up.     |
|   Drag the points; the line shows where the fan sits now. |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QPointF>
#include <QVector>
#include <QWidget>

class TrapShackFanCurve : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackFanCurve(QWidget* parent = nullptr);

    void                SetPoints(const QVector<QPointF>& points);   /* (temp C, percent) */
    QVector<QPointF>    Points() const { return(points); }

    void                SetLive(double temperature, double percent);
    bool                IsDragging() const { return(drag_index >= 0); }

    QSize               sizeHint() const override;
    QSize               minimumSizeHint() const override;

signals:
    void                curveEdited(QVector<QPointF> points);

protected:
    void                paintEvent(QPaintEvent* event) override;
    void                mousePressEvent(QMouseEvent* event) override;
    void                mouseMoveEvent(QMouseEvent* event) override;
    void                mouseReleaseEvent(QMouseEvent* event) override;

private:
    QRectF              Plot() const;
    QPointF             ToScreen(const QPointF& value) const;
    QPointF             ToValue(const QPointF& screen) const;

    QVector<QPointF>    points;
    double              live_temp       = -1.0;
    double              live_percent    = -1.0;
    int                 drag_index      = -1;
    int                 hover_index     = -1;
};
