/*---------------------------------------------------------*\
| TrapShackPairingDialog.cpp                                |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPairingDialog.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "LianLiWirelessManager.h"
#include "ResourceManager.h"
#include "SettingsManager.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

using json = nlohmann::json;

json TrapShackPairingDialog::ReadState()
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return(json::object());
    }

    json state = settings->GetSettings(LianLiWireless::Manager::STATE_KEY);
    return(state.is_object() ? state : json::object());
}

TrapShackPairingDialog::TrapShackPairingDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("Wireless devices");
    setMinimumSize(520, 460);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 26, 28, 24);
    layout->setSpacing(6);

    layout->addWidget(TrapShackUi::MakeLabel("Wireless devices", "PageTitle", this));

    QLabel* intro = TrapShackUi::MakeLabel("Pair Lian Li wireless fans and Strimers to this PC. "
                                           "Make sure they are powered on. Pairing takes a few seconds, "
                                           "and paired devices pick up your current lighting straight away.", "PageSubtitle", this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    layout->addSpacing(14);

    /*-----------------------------------------------------*\
    | Device list                                           |
    \*-----------------------------------------------------*/
    QScrollArea* scroll = new QScrollArea(this);
    scroll->setObjectName("DetailScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    QWidget* host = new QWidget(scroll);
    host->setObjectName("DetailHost");
    list_layout = new QVBoxLayout(host);
    list_layout->setContentsMargins(0, 0, 0, 0);
    list_layout->setSpacing(8);
    list_layout->addStretch(1);
    scroll->setWidget(host);
    layout->addWidget(scroll, 1);

    empty_label = TrapShackUi::MakeLabel("Looking for wireless devices...", "Hint", this);
    empty_label->setAlignment(Qt::AlignCenter);
    layout->addWidget(empty_label);

    /*-----------------------------------------------------*\
    | Footer                                                |
    \*-----------------------------------------------------*/
    layout->addSpacing(10);
    QHBoxLayout* footer = new QHBoxLayout();
    status_label = TrapShackUi::MakeLabel("", "CardText", this);
    status_label->setWordWrap(true);
    footer->addWidget(status_label, 1);

    QPushButton* done = new QPushButton("Done", this);
    done->setCursor(Qt::PointingHandCursor);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(done, 0, Qt::AlignBottom);
    layout->addLayout(footer);

    /*-----------------------------------------------------*\
    | Ask the receiver to listen closely while we are open, |
    | then refresh once a second                            |
    \*-----------------------------------------------------*/
    SendCommand("watch", "");

    refresh_timer.setInterval(1000);
    connect(&refresh_timer, &QTimer::timeout, this, &TrapShackPairingDialog::Refresh);
    refresh_timer.start();

    Refresh();
}

void TrapShackPairingDialog::SendCommand(const std::string& action, const std::string& mac)
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings == nullptr)
    {
        return;
    }

    long long id = QDateTime::currentMSecsSinceEpoch();

    json cmd;
    cmd["id"]     = id;
    cmd["action"] = action;
    cmd["mac"]    = mac;

    if(action != "watch")
    {
        pending_id = id & 0x7FFFFFFF;
    }

    settings->SetSettings(LianLiWireless::Manager::COMMAND_KEY, cmd);
}

void TrapShackPairingDialog::Refresh()
{
    json        state = ReadState();
    std::string dump  = state.dump();

    /*-----------------------------------------------------*\
    | Our request finished                                  |
    \*-----------------------------------------------------*/
    if(pending_id != 0 && state.contains("result") && state["result"].value("id", 0LL) == pending_id)
    {
        pending_id = 0;

        bool    ok      = state["result"].value("ok", false);
        QString message = QString::fromStdString(state["result"].value("message", std::string()));

        status_label->setText(ok ? message : QString("<span style=\"color:%1;\">%2</span>").arg(TrapShackTheme::Warning().name(), message.toHtmlEscaped()));
        last_dump.clear();
    }

    if(dump == last_dump)
    {
        return;
    }

    last_dump = dump;
    Rebuild(state);
}

void TrapShackPairingDialog::Rebuild(const json& state)
{
    /*-----------------------------------------------------*\
    | Clear rows (the stretch stays last)                   |
    \*-----------------------------------------------------*/
    while(list_layout->count() > 1)
    {
        QLayoutItem* item = list_layout->takeAt(0);
        if(item->widget() != nullptr)
        {
            item->widget()->deleteLater();
        }
        delete item;
    }

    bool receiver = state.value("receiver", false);

    if(!receiver)
    {
        std::string status = state.value("status", std::string());
        empty_label->setText(status.empty() ? QString("No Lian Li wireless receiver found. Plug in both the TX and RX dongles.")
                                            : QString::fromStdString(status));
        empty_label->setWordWrap(true);
        empty_label->setVisible(true);
        return;
    }

    const bool busy    = pending_id != 0;
    int        shown   = 0;

    /*-----------------------------------------------------*\
    | Paired first, then available, then other PCs          |
    \*-----------------------------------------------------*/
    const char* order[] = { "paired", "available", "other" };

    for(const char* group : order)
    {
        if(!state.contains("devices") || !state["devices"].is_array())
        {
            break;
        }

        for(const json& device : state["devices"])
        {
            std::string pair_state = device.value("state", std::string());
            if(pair_state != group)
            {
                continue;
            }

            std::string mac  = device.value("mac", std::string());
            QString     name = QString::fromStdString(device.value("name", std::string("Lian Li wireless device")));
            int         fans = device.value("fans", 0);
            int         leds = device.value("leds", 0);

            QFrame*      row        = TrapShackUi::MakeCard(nullptr);
            QHBoxLayout* row_layout = new QHBoxLayout(row);
            row_layout->setContentsMargins(18, 14, 14, 14);
            row_layout->setSpacing(12);

            QVBoxLayout* text = new QVBoxLayout();
            text->setSpacing(2);
            text->addWidget(TrapShackUi::MakeLabel(name, "CardTitle", row));

            QString meta = (fans > 0) ? QString("%1 fan%2  ·  %3 LEDs").arg(fans).arg(fans == 1 ? QString() : QString("s")).arg(leds)
                                      : QString("%1 LEDs").arg(leds);
            text->addWidget(TrapShackUi::MakeLabel(meta, "Hint", row));
            row_layout->addLayout(text, 1);

            if(pair_state == "paired")
            {
                QLabel* pill = TrapShackUi::MakeLabel("Paired", "Hint", row);
                row_layout->addWidget(pill, 0, Qt::AlignVCenter);

                QPushButton* unpair = new QPushButton("Unpair", row);
                TrapShackUi::SetVariant(unpair, "ghost");
                unpair->setCursor(Qt::PointingHandCursor);
                unpair->setEnabled(!busy);
                connect(unpair, &QPushButton::clicked, this, [this, mac, name]()
                {
                    status_label->setText(QString("Unpairing %1...").arg(name));
                    SendCommand("unpair", mac);
                    last_dump.clear();
                    Refresh();
                });
                row_layout->addWidget(unpair, 0, Qt::AlignVCenter);
            }
            else if(pair_state == "available")
            {
                QPushButton* pair = new QPushButton("Pair", row);
                TrapShackUi::SetVariant(pair, "primary");
                pair->setCursor(Qt::PointingHandCursor);
                pair->setEnabled(!busy);
                connect(pair, &QPushButton::clicked, this, [this, mac, name]()
                {
                    status_label->setText(QString("Pairing %1...").arg(name));
                    SendCommand("pair", mac);
                    last_dump.clear();
                    Refresh();
                });
                row_layout->addWidget(pair, 0, Qt::AlignVCenter);
            }
            else
            {
                QLabel* other = TrapShackUi::MakeLabel("Paired to another PC", "Hint", row);
                other->setToolTip("This device is paired to another Lian Li receiver that is switched on. Unpair it there first, or switch that PC off.");
                row_layout->addWidget(other, 0, Qt::AlignVCenter);
            }

            list_layout->insertWidget(list_layout->count() - 1, row);
            shown++;
        }
    }

    empty_label->setVisible(shown == 0);
    if(shown == 0)
    {
        empty_label->setText("Looking for wireless devices... Make sure they are powered on.");
    }
}
