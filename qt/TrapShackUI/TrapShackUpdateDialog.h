/*---------------------------------------------------------*\
| TrapShackUpdateDialog.h                                   |
|                                                           |
|   "Update available": what's new, then download and      |
|   install with a progress bar, all in one window.         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>
#include "TrapShackUpdater.h"

class QLabel;
class QProgressBar;
class QPushButton;
class QTextBrowser;

class TrapShackUpdateDialog : public QDialog
{
    Q_OBJECT

public:
    TrapShackUpdateDialog(const TrapShackUpdater::Release& release, QWidget* parent);

    /*-----------------------------------------------------*\
    | Start straight away (the user already said "Update")  |
    \*-----------------------------------------------------*/
    void                        StartNow();

    /* Can't be closed mid-download */
    void                        reject() override { if(!busy) QDialog::reject(); }

private:
    void                        Start();
    void                        SetBusy(bool busy);
    void                        Failed(const QString& message);

    TrapShackUpdater::Release   release;

    QLabel*                     status      = nullptr;
    QProgressBar*               progress    = nullptr;
    QPushButton*                skip        = nullptr;
    QPushButton*                later       = nullptr;
    QPushButton*                install     = nullptr;
    bool                        busy        = false;
};
