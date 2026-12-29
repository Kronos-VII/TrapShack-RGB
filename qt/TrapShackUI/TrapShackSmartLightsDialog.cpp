/*---------------------------------------------------------*\
| TrapShackSmartLightsDialog.cpp                            |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackNames.h"
#include "TrapShackSmartLightsDialog.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "WLEDController.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

using json = nlohmann::json;

/*---------------------------------------------------------*\
| WLED's settings, with a list to put addresses in          |
\*---------------------------------------------------------*/
static json Settings()
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();
    json             wled     = (settings != nullptr) ? settings->GetSettings(WLED::SETTINGS_KEY) : json::object();

    if(!wled.is_object())
    {
        wled = json::object();
    }
    if(!wled.contains("devices") || !wled["devices"].is_array())
    {
        wled["devices"] = json::array();
    }

    return(wled);
}

static void Save(const json& wled)
{
    SettingsManager* settings = ResourceManager::get()->GetSettingsManager();

    if(settings != nullptr)
    {
        settings->SetSettings(WLED::SETTINGS_KEY, wled);
        settings->SaveSettings();
    }
}

static const char* ABOUT_WLED = "WLED lights on your network are found by themselves. Add one here only if it is missing.";

/*---------------------------------------------------------*\
| A name with a line under it, how it is doing, its button  |
\*---------------------------------------------------------*/
static QWidget* MakeRow(const QString& name, const QString& text, const char* state, const QString& word, QPushButton* button)
{
    QWidget*     row    = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    QVBoxLayout* texts = new QVBoxLayout();
    texts->setSpacing(2);
    for(const auto& line : { std::make_pair(name, "CardTitle"), std::make_pair(text, "CardText") })
    {
        QLabel* label = TrapShackUi::MakeLabel(line.first, line.second, row);
        label->setWordWrap(true);
        texts->addWidget(label);
    }
    layout->addLayout(texts, 1);

    if(state != nullptr)
    {
        QLabel* dot = TrapShackUi::MakeLabel(QString(), "StatusDot", row);
        dot->setFixedSize(9, 9);
        dot->setProperty("state", state);
        layout->addWidget(dot, 0, Qt::AlignVCenter);

        QLabel* status = TrapShackUi::MakeLabel(word, "CardText", row);
        status->setMinimumWidth(110);
        layout->addWidget(status, 0, Qt::AlignVCenter);
    }
    if(button != nullptr)
    {
        layout->addWidget(button, 0, Qt::AlignVCenter);
    }
    return(row);
}

static QString Address(const json& device)
{
    return(device.is_object() && device.contains("ip") && device["ip"].is_string() ? QString::fromStdString(device["ip"].get<std::string>()) : QString());
}

TrapShackSmartLightsDialog::TrapShackSmartLightsDialog(const Actions& given, QWidget* parent) :
    QDialog(parent),
    actions(given)
{
    setWindowTitle("Smart Lights");

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    /*-----------------------------------------------------*\
    | WLED                                                  |
    \*-----------------------------------------------------*/
    QVBoxLayout* wled = TrapShackUi::MakeGroup(layout, "WLED", this);
    found_layout = new QVBoxLayout();
    found_layout->setSpacing(12);
    wled->addLayout(found_layout);

    QHBoxLayout* add_row = new QHBoxLayout();
    add_row->setSpacing(12);
    address_edit = new QLineEdit(this);
    address_edit->setPlaceholderText("IP address, for example 192.168.1.50");
    connect(address_edit, &QLineEdit::returnPressed, this, &TrapShackSmartLightsDialog::AddByAddress);
    add_row->addWidget(address_edit, 1);

    QPushButton* add = new QPushButton("Add", this);
    TrapShackUi::SetVariant(add, "primary");
    add->setCursor(Qt::PointingHandCursor);
    connect(add, &QPushButton::clicked, this, &TrapShackSmartLightsDialog::AddByAddress);
    add_row->addWidget(add);
    wled->addLayout(add_row);

    status_label = TrapShackUi::MakeLabel(ABOUT_WLED, "CardText", this);
    status_label->setWordWrap(true);
    wled->addWidget(status_label);
    layout->addSpacing(10);

    /*-----------------------------------------------------*\
    | Everything else                                       |
    \*-----------------------------------------------------*/
    QVBoxLayout* other     = TrapShackUi::MakeGroup(layout, "Other brands", this);
    QPushButton* setup     = new QPushButton("Set Up", this);
    setup->setCursor(Qt::PointingHandCursor);
    connect(setup, &QPushButton::clicked, this, [this]()
    {
        /* That page takes the place of this one: not before the click is over */
        QTimer::singleShot(0, parentWidget(), actions.others);
    });
    other->addWidget(MakeRow("Hue, Nanoleaf, LIFX, Govee, Elgato, Yeelight", "Also E1.31 and DDP devices", nullptr, QString(), setup));
    layout->addStretch(1);

    Refresh();
}

void TrapShackSmartLightsDialog::DevicesChanged()
{
    if(!added.isEmpty() && !actions.looking())
    {
        status_label->setText(ABOUT_WLED);
        added.clear();
    }
    Refresh();
}

void TrapShackSmartLightsDialog::Refresh()
{
    while(QLayoutItem* item = found_layout->takeAt(0))
    {
        if(item->widget() != nullptr)
        {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }

    const json wled = Settings();
    QStringList saved;
    QStringList answering;

    for(const json& device : wled["devices"])
    {
        if(!Address(device).isEmpty()) saved << Address(device);
    }

    /* One added here can be taken away again */
    const auto show = [this, &saved](const QString& name, const QString& text, const char* state, const QString& word, const QString& address)
    {
        QPushButton* remove = nullptr;
        if(saved.contains(address))
        {
            remove = new QPushButton("Remove", this);
            remove->setCursor(Qt::PointingHandCursor);
            connect(remove, &QPushButton::clicked, this, [this, address]() { Remove(address); });
        }
        found_layout->addWidget(MakeRow(name, text, state, word, remove));
        found_layout->addWidget(TrapShackUi::MakeDivider(this));
    };

    for(RGBController* controller : actions.devices())
    {
        if(controller->GetLocation().rfind("WLED:", 0) != 0)
        {
            continue;
        }

        const QString address = QString::fromStdString(controller->GetDescription()).remove("WLED at ");
        const auto    leds    = controller->GetLEDCount();
        answering << address;
        show(TrapShackNames::Name(controller), QString("%1, %2 LED%3").arg(address).arg(leds).arg(leds == 1 ? "" : "s"), "on", "Connected", address);
    }

    for(const QString& address : saved)
    {
        if(answering.contains(address))
        {
            continue;
        }

        const bool looking = address == added || actions.looking();
        show(address, looking ? "Its name shows here once it answers" : "Check that it is on and the address is right", "warn", looking ? "Looking for it" : "No answer", address);
    }

    if(found_layout->count() == 0)
    {
        found_layout->addWidget(TrapShackUi::MakeLabel(actions.looking() ? "Looking for WLED lights\u2026" : "No WLED lights found yet.", "CardText", this));
    }
}

void TrapShackSmartLightsDialog::Remove(const QString& address)
{
    json wled = Settings();
    json kept = json::array();

    for(const json& device : wled["devices"])
    {
        if(Address(device) != address)
        {
            kept.push_back(device);
        }
    }

    wled["devices"] = kept;
    Save(wled);

    status_label->setText(QString("Removed %1.").arg(address));
    Refresh();
    actions.rescan();
}

void TrapShackSmartLightsDialog::AddByAddress()
{
    QString     address = address_edit->text().trimmed();
    QStringList parts   = address.split('.');
    bool        valid   = (parts.size() == 4);

    for(const QString& part : parts)
    {
        bool ok    = false;
        int  value = part.toInt(&ok);
        if(!ok || value < 0 || value > 255 || part.isEmpty() || part.size() > 3)
        {
            valid = false;
        }
    }

    if(!valid)
    {
        status_label->setText("That doesn't look like an IP address. It should look like 192.168.1.50.");
        return;
    }

    json wled = Settings();

    for(const json& device : wled["devices"])
    {
        if(Address(device) == address)
        {
            status_label->setText("That address is already added.");
            return;
        }
    }

    json entry;
    entry["ip"] = address.toStdString();
    wled["devices"].push_back(entry);

    Save(wled);

    address_edit->clear();
    added = address;
    status_label->setText(QString("Added %1. If it answers, its name shows above in a few seconds.").arg(address));
    Refresh();
    actions.rescan();
}
