/*---------------------------------------------------------*\
| TrapShackHomePage.h                                       |
|                                                           |
|   Home: what your PC is showing right now in a big live   |
|   banner, the state of devices, fans and startup at a     |
|   glance, and one-click colours and scenes.               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>
#include <QTimer>

class QLabel;
class QPushButton;
class TrapShackWindow;

/*---------------------------------------------------------*\
| The big banner: the current effect painted edge to edge   |
\*---------------------------------------------------------*/
class TrapShackHomeHero : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackHomeHero(QWidget* parent = nullptr);
    void        SetLook(int effect, const QColor& color, int brightness, int speed);

protected:
    void        paintEvent(QPaintEvent* event) override;
    void        showEvent(QShowEvent* event) override;
    void        hideEvent(QHideEvent* event) override;

private:
    void        UpdateTimer();

    int         effect      = 0;
    QColor      color       = QColor(0xFF, 0x00, 0x00);
    int         brightness  = 100;
    int         speed       = 50;
    QTimer      timer;
};

class TrapShackHomePage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackHomePage(TrapShackWindow* window);

    void        Refresh();

protected:
    void        showEvent(QShowEvent* event) override;

private:
    QWidget*    BuildHero();
    QWidget*    BuildStats();
    QWidget*    BuildColours();
    QWidget*    BuildScenes();

    TrapShackWindow*    window;

    TrapShackHomeHero*  hero            = nullptr;
    QLabel*             hero_title      = nullptr;
    QLabel*             hero_detail     = nullptr;
    QPushButton*        power_button    = nullptr;

    QLabel*             devices_value   = nullptr;
    QLabel*             devices_detail  = nullptr;
    QLabel*             fans_value      = nullptr;
    QLabel*             fans_detail     = nullptr;
    QLabel*             startup_value   = nullptr;
    QLabel*             startup_detail  = nullptr;
    QPushButton*        startup_button  = nullptr;

    QTimer              refresh_timer;
};
