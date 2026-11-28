/*---------------------------------------------------------*\
| TrapShackRGBLogConsolePage.h                              |
|                                                           |
|   User interface for TrapShack RGB console page           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QFrame>
#include "LogManager.h"

namespace Ui
{
    class TrapShackRGBLogConsolePage;
}

class TrapShackRGBLogConsolePage : public QFrame
{
    Q_OBJECT

public:
    explicit TrapShackRGBLogConsolePage(QWidget *parent = nullptr);
    ~TrapShackRGBLogConsolePage();

private slots:
    void AddLogEntry(PLogMessage message);
    void changeEvent(QEvent *event);
    void on_ComboBoxLogLevel_currentIndexChanged(int);
    void on_ButtonClear_clicked();

private:
    Ui::TrapShackRGBLogConsolePage *ui;

    void Refresh();
};
