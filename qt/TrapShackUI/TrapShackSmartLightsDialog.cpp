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

static QString Address(const json& device)
{
    return(device.is_object() && device.contains("ip") && device["ip"].is_string() ? QString::fromStdString(device["ip"].get<std::string>()) : QString());
}

TrapShackSmartLightsDialog::TrapShackSmartLightsDialog(const Actions& given, QWidget* parent) :
    QDialog(parent),
    actions(given)
{
    setWindowTitle("Smart Lights");
    setMinimumWidth(540);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 26, 28, 24);
    layout->setSpacing(6);

    QLabel* intro = TrapShackUi::MakeLabel("Light strips and room lights on your network take the same colors and effects as your PC.", "PageSubtitle", this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    layout->addSpacing(14);

    /*-----------------------------------------------------*\
    | WLED                                                  |
    \*-----------------------------------------------------*/
    QFrame*      wled_card   = TrapShackUi::MakeCard(this);
    QVBoxLayout* wled_layout = new QVBoxLayout(wled_card);
    wled_layout->setContentsMargins(20, 18, 20, 18);
    wled_layout->setSpacing(6);

    wled_layout->addWidget(TrapShackUi::MakeCardHeading("WLED", wled_card));

    QLabel* wled_text = TrapShackUi::MakeLabel("WLED lights on your network are found automatically, and effects run on the "
                                               "lights themselves. If one isn't found (some routers block discovery), add it by its address.",
                                               "CardText", wled_card);
    wled_text->setWordWrap(true);
    wled_layout->addWidget(wled_text);
    wled_layout->addSpacing(6);

    QWidget* found_host = new QWidget(wled_card);
    found_layout = new QVBoxLayout(found_host);
    found_layout->setContentsMargins(0, 0, 0, 0);
    found_layout->setSpacing(4);
    wled_layout->addWidget(found_host);

    QHBoxLayout* add_row = new QHBoxLayout();
    add_row->setSpacing(10);
    address_edit = new QLineEdit(wled_card);
    address_edit->setPlaceholderText("IP address, for example 192.168.1.50");
    connect(address_edit, &QLineEdit::returnPressed, this, &TrapShackSmartLightsDialog::AddByAddress);
    add_row->addWidget(address_edit, 1);

    QPushButton* add = new QPushButton("Add", wled_card);
    TrapShackUi::SetVariant(add, "primary");
    add->setCursor(Qt::PointingHandCursor);
    connect(add, &QPushButton::clicked, this, &TrapShackSmartLightsDialog::AddByAddress);
    add_row->addWidget(add);
    wled_layout->addSpacing(6);
    wled_layout->addLayout(add_row);

    status_label = TrapShackUi::MakeLabel("", "Hint", wled_card);
    status_label->setWordWrap(true);
    wled_layout->addWidget(status_label);

    layout->addWidget(wled_card);
    layout->addSpacing(10);

    /*-----------------------------------------------------*\
    | Everything else                                       |
    \*-----------------------------------------------------*/
    QFrame*      other_card   = TrapShackUi::MakeCard(this);
    QHBoxLayout* other_layout = new QHBoxLayout(other_card);
    other_layout->setContentsMargins(20, 18, 20, 18);
    other_layout->setSpacing(16);

    QVBoxLayout* other_text = new QVBoxLayout();
    other_text->setSpacing(4);
    other_text->addWidget(TrapShackUi::MakeCardHeading("Other smart lights", other_card));
    QLabel* other_label = TrapShackUi::MakeLabel("Philips Hue, Nanoleaf, LIFX, Govee, Elgato, Yeelight, and E1.31 or DDP devices.",
                                                 "CardText", other_card);
    other_label->setWordWrap(true);
    other_text->addWidget(other_label);
    other_layout->addLayout(other_text, 1);

    QPushButton* setup = new QPushButton("Set Up", other_card);
    setup->setCursor(Qt::PointingHandCursor);
    connect(setup, &QPushButton::clicked, this, [this]()
    {
        /* That page takes the place of this one: not before the click is over */
        QTimer::singleShot(0, parentWidget(), actions.others);
    });
    other_layout->addWidget(setup, 0, Qt::AlignVCenter);

    layout->addWidget(other_card);
    layout->addStretch(1);
    layout->addSpacing(12);

    QHBoxLayout* footer = new QHBoxLayout();
    footer->addStretch(1);
    QPushButton* done = new QPushButton("Done", this);
    done->setCursor(Qt::PointingHandCursor);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    footer->addWidget(done);
    layout->addLayout(footer);

    Refresh();
}

void TrapShackSmartLightsDialog::DevicesChanged()
{
    if(!added.isEmpty() && !actions.looking())
    {
        status_label->clear();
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

    int         found = 0;
    QStringList answering;

    for(RGBController* controller : actions.devices())
    {
        if(controller->GetLocation().rfind("WLED:", 0) != 0)
        {
            continue;
        }

        QString text = QString("%1  ·  %2 LEDs").arg(TrapShackNames::Name(controller)).arg(controller->GetLEDCount());
        found_layout->addWidget(TrapShackUi::MakeLabel(QString::fromUtf8("✓  ") + text, "CardTitle", this));
        answering << QString::fromStdString(controller->GetDescription());
        found++;
    }

    if(found == 0)
    {
        found_layout->addWidget(TrapShackUi::MakeLabel("No WLED lights found yet.", "Hint", this));
    }

    const json wled = Settings();

    for(const json& device : wled["devices"])
    {
        const QString address = Address(device);
        if(address.isEmpty())
        {
            continue;
        }

        QWidget*     row        = new QWidget(this);
        QHBoxLayout* row_layout = new QHBoxLayout(row);
        row_layout->setContentsMargins(0, 0, 0, 0);
        row_layout->addWidget(TrapShackUi::MakeLabel(QString("%1  ·  %2").arg(address, answering.contains("WLED at " + address) ? "Connected"
                                                      : address == added || actions.looking() ? "Looking for it…" : "No answer. Check that it is on and the address is right."),
                                                      "CardText", row), 1);

        QPushButton* remove = new QPushButton("Remove", row);
        TrapShackUi::SetVariant(remove, "ghost");
        remove->setCursor(Qt::PointingHandCursor);
        connect(remove, &QPushButton::clicked, this, [this, address]() { Remove(address); });
        row_layout->addWidget(remove);
        found_layout->addWidget(row);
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
