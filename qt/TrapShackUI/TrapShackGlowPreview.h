/*---------------------------------------------------------*\
| TrapShackGlowPreview.h                                    |
|                                                           |
|   The banner at the top of the Lighting page: a row of    |
|   glowing LEDs showing the current effect and colour.     |
|                                                           |
|   Performance: it only animates while it is on screen     |
|   and the effect actually moves (30 fps, a few dozen      |
|   gradients). A still colour is painted once and then     |
|   costs nothing.                                          |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWidget>

class TrapShackGlowPreview : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackGlowPreview(QWidget* parent = nullptr);

    void            SetState(int effect_id, const QColor& color, int brightness, int speed);
    void            SetTexts(const QString& title, const QString& subtitle, const QString& badge);

    QSize           sizeHint() const override;
    QSize           minimumSizeHint() const override;

    /*-----------------------------------------------------*\
    | Colour of LED "position" (0-1) at time t (seconds).   |
    | Public so the logic can be checked without a screen.  |
    \*-----------------------------------------------------*/
    static QColor   LedColor(int effect_id, const QColor& base, int brightness, int speed, double position, double t);
    static bool     IsAnimated(int effect_id);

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

    QString         title;
    QString         subtitle;
    QString         badge;

    QTimer          frame_timer;
    QElapsedTimer   clock;
};
