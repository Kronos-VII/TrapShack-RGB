/*---------------------------------------------------------*\
| TrapShackRGBDeviceInfoPage.h                              |
|                                                           |
|   User interface for TrapShack RGB device information page |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QFrame>
#include "RGBController.h"

namespace Ui
{
    class TrapShackRGBDeviceInfoPage;
}

class TrapShackRGBDeviceInfoPage : public QFrame
{
    Q_OBJECT

public:
    explicit TrapShackRGBDeviceInfoPage(RGBController *dev, QWidget *parent = nullptr);
    ~TrapShackRGBDeviceInfoPage();

    RGBController* GetController();

private:
    RGBController*             controller;
    Ui::TrapShackRGBDeviceInfoPage* ui;

private slots:
    /*-----------------------------------------------------*\
    | Callback handler                                      |
    \*-----------------------------------------------------*/
    void UpdateInterface();

    /*-----------------------------------------------------*\
    | Retranslate Event Slot                                |
    \*-----------------------------------------------------*/
    void changeEvent(QEvent *event);
};
