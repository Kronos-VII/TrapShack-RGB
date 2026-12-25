/*---------------------------------------------------------*\
| TrapShackGlowPreview.h                                    |
|                                                           |
|   A smooth, rounded swatch that shows an effect: a solid  |
|   colour for Static, a soft gradient for moving effects.  |
|   The same painter draws the effect tiles, the quick      |
|   looks and the "Now showing" swatch, and it uses the     |
|   exact maths the devices run, so what you see is what    |
|   your PC shows.                                          |
|                                                           |
|   Performance: it only animates while it is on screen,    |
|   the window is not minimised and the effect moves. A     |
|   still swatch is painted once and then costs nothing.    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QRectF>
#include <QTimer>
#include <QWidget>

class QPainter;

class TrapShackGlowPreview : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackGlowPreview(QWidget* parent = nullptr);

    void            SetState(int effect_id, const QColor& color, int brightness, int speed);
    void            SetCornerRadius(qreal radius);

    QSize           sizeHint() const override;

    /*-----------------------------------------------------*\
    | Paint an effect into a rounded rectangle at time t.   |
    \*-----------------------------------------------------*/
    static void     Paint(QPainter& painter, const QRectF& area, qreal radius,
                          int effect_id, const QColor& color, int brightness, int speed, double t,
                          const QColor& second = QColor());

    /*-----------------------------------------------------*\
    | Colour of LED "position" (0-1) at time t (seconds),   |
    | from the same maths the sync engine sends to devices. |
    | A second color that is transparent is none            |
    \*-----------------------------------------------------*/
    static QColor   LedColor(int effect_id, const QColor& base, int brightness, int speed, double position, double t, unsigned int index = 0,
                             const QColor& second = QColor(), bool reverse = false);
    static bool     IsAnimated(int effect_id);

    /*-----------------------------------------------------*\
    | Shared clock, so every preview moves in step          |
    \*-----------------------------------------------------*/
    static double   Now();

    /*-----------------------------------------------------*\
    | A good-looking still frame for an effect              |
    \*-----------------------------------------------------*/
    static double   PosterTime(int effect_id);

protected:
    void            paintEvent(QPaintEvent* event) override;
    void            showEvent(QShowEvent* event) override;
    void            hideEvent(QHideEvent* event) override;

private:
    void            UpdateTimer();

    int             effect_id   = 0;
    QColor          color       = QColor(0xFF, 0x00, 0x00);
    int             brightness  = 100;
    int             speed       = 50;
    qreal           radius      = 16.0;

    QTimer          frame_timer;
};
