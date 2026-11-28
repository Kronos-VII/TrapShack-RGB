/*---------------------------------------------------------*\
| TrapShackColorPicker.h                                    |
|                                                           |
|   Modern colour picker: a saturation / brightness field   |
|   with a hue bar underneath                               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QImage>
#include <QWidget>

class TrapShackColorPicker : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackColorPicker(QWidget* parent = nullptr);

    QColor  color() const;
    void    setColor(const QColor& color);

    QSize   sizeHint() const override;

signals:
    void    colorChanged(const QColor color);

protected:
    void    paintEvent(QPaintEvent* event) override;
    void    mousePressEvent(QMouseEvent* event) override;
    void    mouseMoveEvent(QMouseEvent* event) override;
    void    mouseReleaseEvent(QMouseEvent* event) override;
    void    resizeEvent(QResizeEvent* event) override;

private:
    enum DragTarget
    {
        DRAG_NONE,
        DRAG_FIELD,
        DRAG_HUE,
    };

    QRectF  FieldRect() const;
    QRectF  HueRect() const;
    void    RebuildField();
    void    RebuildHue();
    void    HandleDrag(const QPointF& pos);

    qreal       hue         = 0.0;  /* 0-1 */
    qreal       saturation  = 1.0;  /* 0-1 */
    qreal       value       = 1.0;  /* 0-1 */
    DragTarget  drag        = DRAG_NONE;

    QImage      field_image;
    QImage      hue_image;
    qreal       field_hue   = -1.0;
};
