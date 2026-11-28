/*---------------------------------------------------------*\
| TrapShackRGBSegmentExportDialog.h                         |
|                                                           |
|   User interface entry for TrapShack RGB segment export dialog |
|                                                           |
|   Adam Honse <calcprogrammer1@gmail.com>      22 Feb 2026 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>

namespace Ui
{
    class TrapShackRGBSegmentExportDialog;
}

class TrapShackRGBSegmentExportDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackRGBSegmentExportDialog(QWidget *parent = nullptr);
    ~TrapShackRGBSegmentExportDialog();

    bool show();

    QString GetDevice();
    QString GetFilename();
    QString GetVendor();

private:
    Ui::TrapShackRGBSegmentExportDialog* ui;
    QString                         device;
    QString                         filename;
    QString                         vendor;

private slots:
    void changeEvent(QEvent *event);
    void on_ButtonChooseFile_clicked();
};
