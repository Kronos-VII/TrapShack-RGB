/*---------------------------------------------------------*\
| TrapShackRGBSettingsPage.h                                |
|                                                           |
|   User interface for TrapShack RGB settings page          |
|                                                           |
|   Adam Honse <calcprogrammer1@gmail.com>      15 Apr 2026 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>
#include <nlohmann/json.hpp>

namespace Ui
{
    class TrapShackRGBSettingsPage;
}

class TrapShackRGBSettingsPage : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackRGBSettingsPage(QWidget *parent = nullptr);
    ~TrapShackRGBSettingsPage();

    void OnSettingChanged(std::string key, nlohmann::json settings);
    void UpdateInterface();

private:
    /*-----------------------------------------------------*\
    | UI Pointer                                            |
    \*-----------------------------------------------------*/
    Ui::TrapShackRGBSettingsPage*    ui;
};
