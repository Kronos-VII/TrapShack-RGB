/*---------------------------------------------------------*\
| TrapShackSmartLightsDialog.h                              |
|                                                           |
|   Room and smart lights in one place: WLED is found       |
|   automatically (or added by address); Hue, Nanoleaf and  |
|   the rest go to their existing set-up page.              |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>

class QLabel;
class QLineEdit;
class QVBoxLayout;
class TrapShackWindow;

class TrapShackSmartLightsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackSmartLightsDialog(TrapShackWindow* window);

private:
    void            RefreshFound();
    void            AddByAddress();

    TrapShackWindow* window         = nullptr;
    QVBoxLayout*    found_layout    = nullptr;
    QLineEdit*      address_edit    = nullptr;
    QLabel*         status_label    = nullptr;
};
