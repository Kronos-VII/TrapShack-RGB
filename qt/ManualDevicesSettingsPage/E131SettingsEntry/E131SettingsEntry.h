/*---------------------------------------------------------*\
| E131SettingsEntry.h                                       |
|                                                           |
|   User interface for TrapShack RGB E1.31 settings entry   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "BaseManualDeviceEntry.h"

namespace Ui
{
    class E131SettingsEntry;
}

class E131SettingsEntry : public BaseManualDeviceEntry
{
    Q_OBJECT

public:
    explicit E131SettingsEntry(QWidget *parent = nullptr);
    ~E131SettingsEntry();
    void loadFromSettings(const json& data);
    json saveSettings() override;
    bool isDataValid() override;

private:
    Ui::E131SettingsEntry *ui;

private slots:
    void changeEvent(QEvent *event) override;
};
