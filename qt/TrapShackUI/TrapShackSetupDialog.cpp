/*---------------------------------------------------------*\
| TrapShackSetupDialog.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackSetupDialog.h"
#include "TrapShackDevicesPage.h"
#include "TrapShackFanClient.h"
#include "TrapShackLightingPage.h"
#include "TrapShackNames.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "RGBController.h"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
    QFrame* Section(QWidget* parent, const QString& title, const QString& text, QVBoxLayout*& body)
    {
        QFrame* card = TrapShackUi::MakeCard(parent);
        body = new QVBoxLayout(card);
        body->setContentsMargins(22, 18, 22, 20);
        body->setSpacing(10);

        body->addWidget(TrapShackUi::MakeLabel(title, "GroupTitle", card));

        if(!text.isEmpty())
        {
            QLabel* label = TrapShackUi::MakeLabel(text, "CardText", card);
            label->setWordWrap(true);
            body->addWidget(label);
        }

        return(card);
    }

    bool FanControlAvailable(TrapShackWindow* window)
    {
#ifdef _WIN32
        return(window->IsServiceMode()
            && QFile::exists(QDir(QCoreApplication::applicationDirPath()).filePath("fans/TrapShackFans.exe")));
#else
        (void)window;
        return(false);
#endif
    }

    bool DynamicLightingOn()
    {
#ifdef _WIN32
        QSettings lighting("HKEY_CURRENT_USER\\Software\\Microsoft\\Lighting", QSettings::NativeFormat);
        return(lighting.value("AmbientLightingEnabled", 0).toInt() == 1);
#else
        return(false);
#endif
    }
}

TrapShackSetupDialog::TrapShackSetupDialog(TrapShackWindow* parent_window) : QDialog(parent_window)
{
    window = parent_window;

    setWindowTitle("Welcome to TrapShack RGB");
    setMinimumSize(620, 640);
    resize(660, 760);

    QVBoxLayout* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QScrollArea* scroll = new QScrollArea(this);
    QWidget*     host   = new QWidget(scroll);

    scroll->setObjectName("PageScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(host);
    host->setObjectName("DetailHost");

    QVBoxLayout* layout = new QVBoxLayout(host);
    layout->setContentsMargins(30, 26, 30, 18);
    layout->setSpacing(16);

    layout->addWidget(TrapShackUi::MakeLabel("Welcome to TrapShack RGB", "PageTitle", host));

    QLabel* intro = TrapShackUi::MakeLabel("A few quick choices and you're set. You can change any of them later.", "PageSubtitle", host);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    layout->addSpacing(4);

    layout->addWidget(BuildDevices());
    layout->addWidget(BuildColour());

    if(FanControlAvailable(window))
    {
        layout->addWidget(BuildFans());
    }

    if(window->ServiceSupported() && !window->IsServiceMode())
    {
        layout->addWidget(BuildBackground());
    }

    if(QWidget* heads_up = BuildHeadsUp())
    {
        layout->addWidget(heads_up);
    }

    layout->addStretch(1);
    outer->addWidget(scroll, 1);

    /*-----------------------------------------------------*\
    | Done                                                  |
    \*-----------------------------------------------------*/
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setContentsMargins(30, 12, 30, 22);
    buttons->addStretch(1);

    QPushButton* done = new QPushButton("Done", this);
    done->setDefault(true);
    done->setMinimumWidth(120);
    done->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(done, "primary");
    connect(done, &QPushButton::clicked, this, &TrapShackSetupDialog::Finish);

    buttons->addWidget(done);
    outer->addLayout(buttons);
}

QWidget* TrapShackSetupDialog::BuildDevices()
{
    std::vector<RGBController*> controllers = window->Controllers();
    QVBoxLayout*                body;

    QString text = controllers.empty()
                 ? QString("No lighting devices were found yet. Anything detected later shows up on the Devices page by itself.")
                 : QString("TrapShack RGB found %1 device%2 and set them up for you, LED counts included.")
                       .arg(controllers.size()).arg(controllers.size() == 1 ? QString() : QString("s"));

    QFrame* card = Section(this, "Your devices", text, body);

    for(RGBController* controller : controllers)
    {
        QLabel* row = TrapShackUi::MakeLabel(QString::fromUtf8("·  ") + TrapShackNames::Name(controller), "CardText", card);
        body->addWidget(row);
    }

    if(!controllers.empty())
    {
        QLabel* hint = TrapShackUi::MakeLabel("Tip: give devices your own names (like \"Front fans\") with Rename on each device's page.", "Hint", card);
        hint->setWordWrap(true);
        body->addSpacing(4);
        body->addWidget(hint);
    }

    return(card);
}

QWidget* TrapShackSetupDialog::BuildColour()
{
    QVBoxLayout* body;
    QFrame*      card = Section(this, "Pick a colour", "Click one to light up every device. Effects are on the Effects page.", body);

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(10);

    for(const QPair<QString, QColor>& pick : TrapShackLightingPage::QuickColors())
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(pick.second, pick.first, 30, card);
        QColor           color  = pick.second;

        connect(swatch, &QAbstractButton::clicked, this, [this, color]()
        {
            window->LightingPage()->ApplyStaticToAll(color);
        });

        row->addWidget(swatch);
    }

    row->addStretch(1);
    body->addLayout(row);

    return(card);
}

QWidget* TrapShackSetupDialog::BuildFans()
{
    QVBoxLayout* body;
    QFrame*      card = Section(this, "Fans",
                                "TrapShack Fan Control can run your fans, or leave them to your BIOS. "
                                "Every preset goes to full speed if anything gets too hot.", body);

    fans       = new TrapShackFanClient(this);
    fan_choice = new QButtonGroup(this);
    fan_choice->setExclusive(true);

    struct Choice { const char* key; const char* label; };
    const Choice choices[] =
    {
        { "bios",        "Leave to BIOS" },
        { "quiet",       "Quiet" },
        { "balanced",    "Balanced" },
        { "performance", "Performance" },
    };

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);

    for(const Choice& choice : choices)
    {
        QPushButton* button = new QPushButton(choice.label, card);
        QString      key    = choice.key;

        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        TrapShackUi::SetVariant(button, "chip");
        fan_choice->addButton(button);
        row->addWidget(button);

        if(key == "bios")
        {
            button->setChecked(true);
        }

        connect(button, &QPushButton::clicked, this, [this, key]()
        {
            QJsonObject command;
            command["cmd"] = QString("set");

            if(key == "bios")
            {
                command["enabled"] = false;
            }
            else
            {
                command["preset"] = key;
            }

            fans->Send(command);
        });
    }

    row->addStretch(1);
    body->addLayout(row);

    return(card);
}

QWidget* TrapShackSetupDialog::BuildBackground()
{
    QVBoxLayout* body;
    QFrame*      card = Section(this, "Keep it running in the background", QString(), body);

    QHBoxLayout* row   = new QHBoxLayout();
    QLabel*      text  = TrapShackUi::MakeLabel("Recommended. Your lighting comes back by itself at start-up and keeps running with this app closed, "
                                                 "using very little memory. Fan Control needs it too. Windows will ask for permission once.",
                                                 "CardText", card);
    text->setWordWrap(true);

    service_toggle = new TrapShackToggle(card);
    service_toggle->setChecked(true);

    row->addWidget(text, 1);
    row->addSpacing(16);
    row->addWidget(service_toggle, 0, Qt::AlignVCenter);
    body->addLayout(row);

    return(card);
}

/*---------------------------------------------------------*\
| Only shown when something would get in the way            |
\*---------------------------------------------------------*/
QWidget* TrapShackSetupDialog::BuildHeadsUp()
{
    bool dynamic = DynamicLightingOn();
    int  notices = window->DevicesPage() ? window->DevicesPage()->NoticeCount() : 0;

    if(!dynamic && notices == 0)
    {
        return(nullptr);
    }

    QVBoxLayout* body;
    QFrame*      card = Section(this, "Before you start", QString(), body);

    if(dynamic)
    {
        QHBoxLayout* row  = new QHBoxLayout();
        QLabel*      text = TrapShackUi::MakeLabel("Windows Dynamic Lighting is on. It takes over motherboard and other lighting, "
                                                    "so some lights may ignore TrapShack RGB. Turn off \"Use Dynamic Lighting on my devices\".",
                                                    "CardText", card);
        text->setWordWrap(true);

        QPushButton* open = new QPushButton("Open settings", card);
        open->setCursor(Qt::PointingHandCursor);
        connect(open, &QPushButton::clicked, this, []() { QDesktopServices::openUrl(QUrl("ms-settings:personalization-lighting")); });

        row->addWidget(text, 1);
        row->addSpacing(12);
        row->addWidget(open, 0, Qt::AlignVCenter);
        body->addLayout(row);
    }

    if(notices > (dynamic ? 1 : 0))
    {
        QLabel* text = TrapShackUi::MakeLabel("The Devices page lists anything else that's stopping lights from working, with a fix for each.", "CardText", card);
        text->setWordWrap(true);
        body->addWidget(text);
    }

    return(card);
}

void TrapShackSetupDialog::Finish()
{
    bool turn_on_service = (service_toggle != nullptr) && service_toggle->isChecked();

    accept();

    /*-----------------------------------------------------*\
    | Last, because switching to the service hands the      |
    | hardware over and restarts the app                    |
    \*-----------------------------------------------------*/
    if(turn_on_service)
    {
        TrapShackTheme::Settings()->setValue("setup/done", true);
        TrapShackTheme::Settings()->sync();
        window->SetServiceEnabled(true);
    }
}
