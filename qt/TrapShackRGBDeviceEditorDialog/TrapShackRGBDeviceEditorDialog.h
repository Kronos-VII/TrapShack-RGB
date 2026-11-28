/*---------------------------------------------------------*\
| TrapShackRGBDeviceEditorDialog.h                          |
|                                                           |
|   User interface for TrapShack RGB device editor dialog   |
|                                                           |
|   Adam Honse <calcprogrammer1@gmail.com>      15 Apr 2026 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>
#include "RGBController.h"

namespace Ui
{
    class TrapShackRGBDeviceEditorDialog;
}

class TrapShackRGBDeviceEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackRGBDeviceEditorDialog(RGBController *dev, QWidget *parent = nullptr);
    ~TrapShackRGBDeviceEditorDialog();

    int show();
    void OnSettingChanged(std::string key, nlohmann::json settings);

private slots:
    void changeEvent(QEvent *event);
    void on_ButtonResetDeviceConfiguration_clicked();
    void on_LineEditDeviceName_textChanged(const QString& arg1);

private:
    /*-----------------------------------------------------*\
    | UI Pointer                                            |
    \*-----------------------------------------------------*/
    Ui::TrapShackRGBDeviceEditorDialog*  ui;

    /*-----------------------------------------------------*\
    | Device pointer                                        |
    \*-----------------------------------------------------*/
    RGBController*                  edit_dev;

    /*-----------------------------------------------------*\
    | Device flags                                          |
    \*-----------------------------------------------------*/
    controller_flags                edit_flags;

    /*-----------------------------------------------------*\
    | Device configuration                                  |
    \*-----------------------------------------------------*/
    nlohmann::json                  device_configuration;
};
