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
#include <functional>
#include <vector>

class QLabel;
class QLineEdit;
class QVBoxLayout;
class RGBController;

class TrapShackSmartLightsDialog : public QDialog
{
    Q_OBJECT

public:
    struct Actions
    {
        std::function<std::vector<RGBController*>()>    devices;
        std::function<void()>                           rescan;
        std::function<bool()>                           looking;    /* a scan is running */
        std::function<void()>                           others;     /* the page for every other kind of light */
    };

    TrapShackSmartLightsDialog(const Actions& actions, QWidget* parent);

    void            Refresh();      /* what is found, and what was added by address */
    void            DevicesChanged();

private:
    void            AddByAddress();
    void            Remove(const QString& address);

    Actions         actions;
    QVBoxLayout*    found_layout    = nullptr;
    QLineEdit*      address_edit    = nullptr;
    QString         added;          /* just now: the scan that looks for it isn't over */
    QLabel*         status_label    = nullptr;
};
