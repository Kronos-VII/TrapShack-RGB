/*---------------------------------------------------------*\
| TrapShackRGBHardwareIDsDialog.h                           |
|                                                           |
|   User interface for TrapShack RGB Hardware IDs dialog    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>

namespace Ui
{
    class TrapShackRGBHardwareIDsDialog;
}

class TrapShackRGBHardwareIDsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackRGBHardwareIDsDialog(QWidget *parent = nullptr);
    ~TrapShackRGBHardwareIDsDialog();

    int show();

private slots:
    void on_CopyToClipboardButton_clicked();

private:
    Ui::TrapShackRGBHardwareIDsDialog *ui;
    QStringList strings;
};
