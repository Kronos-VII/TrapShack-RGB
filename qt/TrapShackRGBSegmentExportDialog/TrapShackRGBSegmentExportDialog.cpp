/*---------------------------------------------------------*\
| TrapShackRGBSegmentExportDialog.cpp                       |
|                                                           |
|   User interface entry for TrapShack RGB segment export dialog |
|                                                           |
|   Adam Honse <calcprogrammer1@gmail.com>      22 Feb 2026 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <QFileDialog>
#include "TrapShackRGBSegmentExportDialog.h"
#include "ui_TrapShackRGBSegmentExportDialog.h"

TrapShackRGBSegmentExportDialog::TrapShackRGBSegmentExportDialog(QWidget *parent) :
    QDialog(parent), ui(new Ui::TrapShackRGBSegmentExportDialog)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
}

TrapShackRGBSegmentExportDialog::~TrapShackRGBSegmentExportDialog()
{
    delete ui;
}

void TrapShackRGBSegmentExportDialog::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
    }
}

bool TrapShackRGBSegmentExportDialog::show()
{
    int result = this->exec();

    if(result == QDialog::Rejected)
    {
        return(false);
    }
    else
    {
        filename    = ui->LineEditFile->text();
        vendor      = ui->LineEditVendor->text();
        device      = ui->LineEditDevice->text();
    }

    return(true);
}

QString TrapShackRGBSegmentExportDialog::GetDevice()
{
    return(device);
}

QString TrapShackRGBSegmentExportDialog::GetFilename()
{
    return(filename);
}

QString TrapShackRGBSegmentExportDialog::GetVendor()
{
    return(vendor);
}

void TrapShackRGBSegmentExportDialog::on_ButtonChooseFile_clicked()
{
    QFileDialog file_dialog(this);

    file_dialog.setFileMode(QFileDialog::AnyFile);
    file_dialog.setNameFilter("*.json");
    file_dialog.setDefaultSuffix(".json");
    file_dialog.setWindowTitle("Export Configuration");

    if(file_dialog.exec())
    {
        QStringList     selected_files  = file_dialog.selectedFiles();
        QString         filename        = selected_files[0];

        ui->LineEditFile->setText(filename);
    }
}

