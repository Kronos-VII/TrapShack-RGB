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
#include <QElapsedTimer>
#include <QStringList>
#include <QTimer>
#include "nlohmann/json.hpp"

class QLabel;
class QPushButton;
class QScrollArea;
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
    void                    PairNextQueued();
    QWidget*                MakeGroupLabel(const QString& text);

    QVBoxLayout*            list_layout     = nullptr;
    QLabel*                 status_label    = nullptr;
    QLabel*                 empty_label     = nullptr;
    QScrollArea*            scroll          = nullptr;
    QPushButton*            pair_all        = nullptr;
    QStringList             pair_queue;     /* "Pair All": one at a time            */
    qsizetype               pair_total      = 0;
    QStringList             available_macs;
    QTimer                  refresh_timer;
    std::string             last_dump;
    long long               pending_id      = 0;
    QElapsedTimer           pending_for;
};
