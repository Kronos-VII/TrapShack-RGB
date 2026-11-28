/*---------------------------------------------------------*\
| TrapShackDeviceView.h                                     |
|                                                           |
|   The page for one device: its own effects as one-click   |
|   chips, colour, brightness, speed and its zones.  The    |
|   full OpenRGB-style editor stays one click away under    |
|   "Advanced controls".                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QList>
#include <QTimer>
#include <QWidget>

class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class QVBoxLayout;
class RGBController;
class TrapShackColorPicker;
class TrapShackSwatch;

class TrapShackDeviceView : public QWidget
{
    Q_OBJECT

public:
    TrapShackDeviceView(RGBController* controller, QWidget* parent = nullptr);

signals:
    /*-----------------------------------------------------*\
    | The device's lighting or zones changed (so startup    |
    | lighting can be saved)                                |
    \*-----------------------------------------------------*/
    void                    LightingChanged();

    /*-----------------------------------------------------*\
    | The person asked for the full editor                  |
    \*-----------------------------------------------------*/
    void                    AdvancedRequested();

    /*-----------------------------------------------------*\
    | "Use this colour everywhere"                          |
    \*-----------------------------------------------------*/
    void                    ApplyColorEverywhere(const QColor& color);

private:
    QWidget*                BuildEffectCard();
    QWidget*                BuildColorCard();
    QWidget*                BuildZonesCard();

    void                    SelectMode(int mode);
    void                    RefreshForMode();
    void                    SetColor(const QColor& color, bool from_picker);
    void                    PushColor(bool final_write);
    void                    PushModeParams();

    bool                    ModeTakesColor(int mode) const;
    bool                    ModeSavesToFlash(int mode) const;
    QColor                  CurrentColor() const;

    RGBController*          controller;

    QList<QPushButton*>     mode_chips;
    QLabel*                 mode_hint           = nullptr;

    QWidget*                color_card          = nullptr;
    TrapShackColorPicker*   picker              = nullptr;
    QList<TrapShackSwatch*> swatches;
    QLabel*                 color_hint          = nullptr;

    QWidget*                brightness_row      = nullptr;
    QSlider*                brightness_slider   = nullptr;
    QLabel*                 brightness_value    = nullptr;
    QWidget*                speed_row           = nullptr;
    QSlider*                speed_slider        = nullptr;
    QLabel*                 speed_value         = nullptr;

    QColor                  color;
    bool                    updating            = false;

    QTimer                  live_timer;     /* ~20 updates a second while dragging   */
    QTimer                  final_timer;    /* one write after the last change       */
    QTimer                  params_timer;
};
