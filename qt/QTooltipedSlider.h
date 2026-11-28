/*---------------------------------------------------------*\
| QTooltipedSlider.h                                        |
|                                                           |
|   Qt widget for TrapShack RGB tooltiped slider            |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QSlider>

class QTooltipedSlider : public QSlider
{
    Q_OBJECT

public:
    explicit QTooltipedSlider(QWidget *parent = nullptr);
};
