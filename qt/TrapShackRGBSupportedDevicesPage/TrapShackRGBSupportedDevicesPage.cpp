/*---------------------------------------------------------*\
| TrapShackRGBSupportedDevicePage.cpp                       |
|                                                           |
|   User interface for enabling and disabling devices       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackRGBSupportedDevicesPage.h"
#include "ui_TrapShackRGBSupportedDevicesPage.h"
#include "ResourceManager.h"
#include "TrapShackRGBHardwareIDsDialog.h"

TrapShackRGBSupportedDevicesPage::TrapShackRGBSupportedDevicesPage(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TrapShackRGBSupportedDevicesPage)
{
    ui->setupUi(this);

    /*-----------------------------------------------------*\
    | Create a detector table model and a sort model and    |
    | set them                                              |
    \*-----------------------------------------------------*/
    detectorTableModel = new DetectorTableModel;
    detectorSortModel = new QSortFilterProxyModel;

    detectorSortModel->setSortRole(Qt::EditRole);
    detectorSortModel->setSourceModel(detectorTableModel);
    ui->SupportedDevicesTable->setModel(detectorSortModel);

    /*-----------------------------------------------------*\
    | Disable header, enable sorting, and sort in ascending |
    | order                                                 |
    \*-----------------------------------------------------*/
    ui->SupportedDevicesTable->verticalHeader()->setVisible(0);
    ui->SupportedDevicesTable->setSortingEnabled(true);
    ui->SupportedDevicesTable->sortByColumn(0, Qt::AscendingOrder);

    /*-----------------------------------------------------*\
    | Resize columns to fit the contents                    |
    \*-----------------------------------------------------*/
    ui->SupportedDevicesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
}

TrapShackRGBSupportedDevicesPage::~TrapShackRGBSupportedDevicesPage()
{
    delete ui;
}

void TrapShackRGBSupportedDevicesPage::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
    }
}

bool TrapShackRGBSupportedDevicesPage::saveIfChanged()
{
    if(!detectorTableModel->hasChanges())
    {
        return(false);
    }

    detectorTableModel->applySettings();
    return(true);
}

void TrapShackRGBSupportedDevicesPage::on_SaveButton_clicked()
{
    detectorTableModel->applySettings();
}

void TrapShackRGBSupportedDevicesPage::on_GetHardwareIDsButton_clicked()
{
    TrapShackRGBHardwareIDsDialog dialog(this);
    dialog.show();
}

void TrapShackRGBSupportedDevicesPage::on_Filter_textChanged(const QString &arg1)
{
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    detectorSortModel->setFilterRegularExpression(QRegularExpression(arg1 , QRegularExpression::CaseInsensitiveOption));
#else
    detectorSortModel->setFilterRegExp(QRegExp(arg1, Qt::CaseInsensitive));
#endif
}

void TrapShackRGBSupportedDevicesPage::on_ToggleAllCheckbox_toggled(const bool checked)
{
    detectorTableModel->toggleAll(checked, detectorSortModel);
}
