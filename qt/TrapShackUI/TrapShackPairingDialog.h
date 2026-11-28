/*---------------------------------------------------------*\
| TrapShackPairingDialog.h                                  |
|                                                           |
|   Pair / unpair Lian Li wireless fans and Strimers. Talks |
|   to whichever process owns the dongle (the background    |
|   service, or this app) through two settings keys.        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QDialog>
#include <QTimer>
#include "nlohmann/json.hpp"

class QLabel;
class QVBoxLayout;

class TrapShackPairingDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrapShackPairingDialog(QWidget* parent = nullptr);

    /*-----------------------------------------------------*\
    | Wireless receiver state, or an empty object           |
    \*-----------------------------------------------------*/
    static nlohmann::json   ReadState();

private slots:
    void                    Refresh();

private:
    void                    SendCommand(const std::string& action, const std::string& mac);
    void                    Rebuild(const nlohmann::json& state);

    QVBoxLayout*            list_layout     = nullptr;
    QLabel*                 status_label    = nullptr;
    QLabel*                 empty_label     = nullptr;
    QTimer                  refresh_timer;
    std::string             last_dump;
    long long               pending_id      = 0;
    QString                 pending_text;
};
