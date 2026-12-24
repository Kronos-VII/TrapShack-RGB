/*---------------------------------------------------------*\
| TrapShackRGBSupportedDevicePage.h                         |
|                                                           |
|   User interface for enabling and disabling devices       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>
#include <QSortFilterProxyModel>
#include "DetectorTableModel.h"

namespace Ui
{
    class TrapShackRGBSupportedDevicesPage;
}

class TrapShackRGBSupportedDevicesPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackRGBSupportedDevicesPage(QWidget *parent = nullptr);
    ~TrapShackRGBSupportedDevicesPage();

    bool saveIfChanged();   /* for leaving the page; true if anything was saved */

    DetectorTableModel* detectorTableModel;
    QSortFilterProxyModel* detectorSortModel;

private slots:
    void changeEvent(QEvent *event);
    void on_SaveButton_clicked();
    void on_GetHardwareIDsButton_clicked();

    void on_Filter_textChanged(const QString &arg1);

    void on_ToggleAllCheckbox_toggled(const bool checked);

private:
    Ui::TrapShackRGBSupportedDevicesPage *ui;
};
