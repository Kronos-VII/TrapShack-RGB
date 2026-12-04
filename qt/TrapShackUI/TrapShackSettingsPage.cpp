/*---------------------------------------------------------*\
| TrapShackSettingsPage.cpp                                 |
|                                                           |
|   Appearance, startup / background service, devices,      |
|   advanced tools and about                                |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackSettingsPage.h"
#include "TrapShackUpdater.h"
#include "TrapShackConflicts.h"
#include "TrapShackDevicesPage.h"
#ifdef _WIN32
#include "TrapShackService.h"
#endif
#include <QMessageBox>
#include <QScrollArea>
#include <QVector>
#include <QButtonGroup>
#include <QStackedWidget>
#include <thread>
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"
#include "TrapShackLightingPage.h"
#include "ResourceManager.h"
#include "RGBController.h"

#include <QColorDialog>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>
#include <QUrl>
#include <QTimer>
#include <QSettings>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QShowEvent>
#include <QStyle>
#include <QVBoxLayout>

#include <functional>
#include <utility>

TrapShackSettingsPage::TrapShackSettingsPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Settings", "Make TrapShack RGB yours. Everything here is saved straight away.");

    /*-----------------------------------------------------*\
    | Sections: a list on the left, one section at a time   |
    | on the right                                          |
    \*-----------------------------------------------------*/
    struct Section { QString name; QString hint; QWidget* card; };
    const QVector<Section> list =
    {
        { "Appearance",            "Accent colour and drawing", BuildAppearanceCard() },
        { "Startup & background",  "Restore at startup, sign-in and tray",   BuildStartupCard()    },
        { "Lighting",              "Sync and effects on every device",       BuildEffectsCard()    },
        { "Other RGB apps",        "Apps that can fight over your lights",   BuildConflictsCard()  },
        { "Devices & advanced",    "Rescan, network devices, logs",          BuildDevicesCard()    },
        { "About & updates",       "Version and automatic updates",          BuildAboutCard()      },
    };

    QHBoxLayout* split = new QHBoxLayout();
    split->setSpacing(28);

    QWidget*     nav        = new QWidget(this);
    QVBoxLayout* nav_layout = new QVBoxLayout(nav);
    nav->setFixedWidth(248);
    nav_layout->setContentsMargins(0, 0, 0, 0);
    nav_layout->setSpacing(4);

    sections      = new QStackedWidget(this);
    section_group = new QButtonGroup(this);

    for(int index = 0; index < list.size(); index++)
    {
        QPushButton* button = new QPushButton(nav);
        button->setObjectName("SettingsSection");
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(62);

        QVBoxLayout* texts = new QVBoxLayout(button);
        texts->setContentsMargins(16, 10, 14, 10);
        texts->setSpacing(2);
        for(const auto& [text, name] : { std::pair<QString, const char*>(list[index].name, "SectionName"), std::pair<QString, const char*>(list[index].hint, "SectionHint") })
        {
            QLabel* label = new QLabel(text, button);
            label->setObjectName(name);
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
            texts->addWidget(label);
        }

        section_group->addButton(button, index);
        nav_layout->addWidget(button);
        sections->addWidget(list[index].card);
    }

    nav_layout->addStretch(1);

    connect(section_group, &QButtonGroup::idClicked, this, [this](int index) { ShowSection(index); });

    split->addWidget(nav, 0, Qt::AlignTop);
    split->addWidget(sections, 1, Qt::AlignTop);
    body->addLayout(split);
    body->addStretch(1);

    ShowSection(TrapShackTheme::Settings()->value("settings/section", 0).toInt());

    connect(window, &TrapShackWindow::ServiceStateChanged, this, &TrapShackSettingsPage::RefreshServiceRow);
    connect(window, &TrapShackWindow::DevicesChanged,      this, &TrapShackSettingsPage::RefreshServiceRow);
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackSettingsPage::RefreshAccentSwatches);

    RefreshAccentSwatches();
    RefreshServiceRow();
}

void TrapShackSettingsPage::ShowSection(int index)
{
    index = qBound(0, index, sections->count() - 1);

    /* Only the shown section counts toward the page's height */
    for(int other = 0; other < sections->count(); other++)
    {
        sections->widget(other)->setSizePolicy(other == index ? QSizePolicy::Preferred : QSizePolicy::Ignored,
                                               other == index ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    }

    sections->setCurrentIndex(index);
    section_group->button(index)->setChecked(true);
    sections->adjustSize();
    TrapShackTheme::Settings()->setValue("settings/section", index);
}

void TrapShackSettingsPage::showEvent(QShowEvent* event)
{
    /*-----------------------------------------------------*\
    | Only ask Windows about the service when the page is   |
    | actually looked at                                    |
    \*-----------------------------------------------------*/
    RefreshServiceRow();
    RefreshConflicts();

    login_toggle->blockSignals(true);
    login_toggle->setChecked(window->LaunchAtLogin());
    login_toggle->blockSignals(false);

    QWidget::showEvent(event);
}

QWidget* TrapShackSettingsPage::MakeSettingRow(const QString& title, const QString& description, QWidget* control)
{
    QWidget*        row     = new QWidget(this);
    QHBoxLayout*    layout  = new QHBoxLayout(row);
    QVBoxLayout*    texts   = new QVBoxLayout();

    layout->setContentsMargins(0, 12, 0, 12);
    layout->setSpacing(24);
    texts->setSpacing(3);

    QLabel* title_label = TrapShackUi::MakeLabel(title, "CardTitle", row);
    texts->addWidget(title_label);

    if(!description.isEmpty())
    {
        QLabel* description_label = TrapShackUi::MakeLabel(description, "CardText", row);
        description_label->setWordWrap(true);
        texts->addWidget(description_label);
    }

    layout->addLayout(texts, 1);

    if(control != nullptr)
    {
        control->setParent(row);
        layout->addWidget(control, 0, Qt::AlignVCenter);
    }

    return(row);
}

/*---------------------------------------------------------*\
| Other RGB apps                                            |
|                                                           |
|   Every RGB app found running, what it can fight over,    |
|   and a choice: ignore it (no more warnings) or, for one  |
|   that runs as a Windows service, turn that service off.  |
\*---------------------------------------------------------*/
QWidget* TrapShackSettingsPage::BuildConflictsCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 16);
    layout->setSpacing(0);

    layout->addWidget(TrapShackUi::MakeCardHeading("Other RGB apps", card));
    layout->addSpacing(4);

    QLabel* intro = TrapShackUi::MakeLabel("Apps that can change the same lights as TrapShack RGB. If one is needed for something else "
                                           "(Armoury Crate for an ASUS cooler, say), choose Ignore and TrapShack won't warn about it again.",
                                           "CardText", card);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    layout->addSpacing(6);

    conflicts_list = new QVBoxLayout();
    conflicts_list->setSpacing(0);
    layout->addLayout(conflicts_list);

    conflicts_card = card;
    RefreshConflicts();

    return(card);
}

void TrapShackSettingsPage::RefreshConflicts()
{
    if(conflicts_list == nullptr)
    {
        return;
    }

    while(QLayoutItem* item = conflicts_list->takeAt(0))
    {
        if(item->widget() != nullptr)
        {
            item->widget()->deleteLater();
        }
        delete item;
    }

    QStringList vendors;
    for(RGBController* controller : window->Controllers())
    {
        vendors.append(QString::fromStdString(controller->GetVendor() + " " + controller->GetName()));
    }

    std::vector<TrapShackConflicts::App> apps = TrapShackConflicts::Running(vendors);

    if(apps.empty())
    {
        conflicts_list->addWidget(MakeSettingRow("Nothing to worry about", "No other RGB apps are running right now.", nullptr));
        return;
    }

    bool first = true;

    for(const TrapShackConflicts::App& app : apps)
    {
        if(!first)
        {
            conflicts_list->addWidget(TrapShackUi::MakeDivider(conflicts_card));
        }
        first = false;

        QWidget*     buttons = new QWidget();
        QHBoxLayout* row     = new QHBoxLayout(buttons);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);

#ifdef _WIN32
        if(!app.services.isEmpty())
        {
            QPushButton* off = new QPushButton("Turn off service", buttons);
            off->setCursor(Qt::PointingHandCursor);
            TrapShackUi::SetVariant(off, "ghost");
            QStringList services = app.services;
            QString     name     = app.name;

            connect(off, &QPushButton::clicked, this, [this, services, name]()
            {
                QMessageBox box(this);
                box.setWindowTitle("Turn off " + name + "?");
                box.setText(QString("This stops %1's background service (%2) and sets it to start by hand.").arg(name, services.join(", ")));
                box.setInformativeText("Anything that needs it stops working too, for example an ASUS cooler's lighting or screen for "
                                       "Armoury Crate. Uninstalling TrapShack RGB puts it back. Windows will ask for permission.");
                QPushButton* yes = box.addButton("Turn off", QMessageBox::AcceptRole);
                box.addButton("Cancel", QMessageBox::RejectRole);
                box.exec();

                if(box.clickedButton() != yes)
                {
                    return;
                }

                std::wstring args = L"--disable-conflicts " + services.join(",").toStdWString();
                std::thread([this, args]()
                {
                    TrapShackService::RunElevated(args);
                    QMetaObject::invokeMethod(this, [this]()
                    {
                        RefreshConflicts();
                        window->RescanDevices();
                    }, Qt::QueuedConnection);
                }).detach();
            });

            row->addWidget(off);
        }
#endif

        QPushButton* ignore = new QPushButton(app.ignored ? "Stop ignoring" : "Ignore", buttons);
        ignore->setCursor(Qt::PointingHandCursor);
        if(app.ignored)
        {
            TrapShackUi::SetVariant(ignore, "ghost");
        }

        QString id      = app.id;
        bool    ignored = app.ignored;
        connect(ignore, &QPushButton::clicked, this, [this, id, ignored]()
        {
            TrapShackConflicts::SetIgnored(id, !ignored);
            RefreshConflicts();
            window->DevicesPage()->RefreshNotices();
        });
        row->addWidget(ignore);

        QString title = app.name;
        if(app.ignored)
        {
            title += "  ·  ignored";
        }
        else if(!app.relevant)
        {
            title += "  ·  doesn't affect this PC's devices";
        }

        conflicts_list->addWidget(MakeSettingRow(title, app.affects + " " + app.advice, buttons));
    }
}

void TrapShackSettingsPage::ShowConflicts()
{
    RefreshConflicts();
    ShowSection(3);

    if(QScrollArea* scroll = findChild<QScrollArea*>())
    {
        QTimer::singleShot(0, this, [this, scroll]() { scroll->ensureWidgetVisible(conflicts_card, 0, 24); });
    }
}

/*---------------------------------------------------------*\
| Effects                                                   |
\*---------------------------------------------------------*/
QWidget* TrapShackSettingsPage::BuildEffectsCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 16);
    layout->setSpacing(0);

    layout->addWidget(TrapShackUi::MakeCardHeading("Effects", card));
    layout->addSpacing(4);

    sync_toggle = new TrapShackToggle();
    sync_toggle->setChecked(window->LightingPage()->SyncEnabled());

    connect(sync_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        window->LightingPage()->SetSyncEnabled(checked);
    });

    layout->addWidget(MakeSettingRow("Sync effects across all devices",
        "Keeps moving effects like Rainbow and Breathing in step on every device, whatever the brand. "
        "Uses a little CPU while a moving effect is on, and nothing otherwise. "
        "Lian Li wireless devices keep their own timing.", sync_toggle));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    TrapShackToggle* fill_toggle = new TrapShackToggle();
    fill_toggle->setChecked(window->LightingPage()->FillInEnabled());

    connect(fill_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        window->LightingPage()->SetFillInEnabled(checked);
    });

    layout->addWidget(MakeSettingRow("Show every effect on every device",
        "When a device doesn't have an effect built in, TrapShack draws it for that device so everything matches. "
        "Turn off to use the closest built-in effect instead, which costs nothing. Scenes are always drawn.", fill_toggle));

    return(card);
}

/*---------------------------------------------------------*\
| Appearance                                                |
\*---------------------------------------------------------*/
QWidget* TrapShackSettingsPage::BuildAppearanceCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(6);

    layout->addWidget(TrapShackUi::MakeCardHeading("Appearance", card));

    layout->addWidget(MakeSettingRow("Accent colour",
        "Colours the whole app. Black and red is the TrapShack default.", nullptr));

    QHBoxLayout* swatch_row = new QHBoxLayout();
    swatch_row->setSpacing(4);

    for(const TrapShackAccentPreset& preset : TrapShackTheme::Presets())
    {
        TrapShackSwatch* swatch = new TrapShackSwatch(preset.color, preset.name, 28, card);
        QColor           color  = preset.color;

        connect(swatch, &QAbstractButton::clicked, this, [this, color]()
        {
            follow_toggle->setChecked(false);
            TrapShackTheme::Get()->SetAccent(color);
        });

        accent_swatches.append(swatch);
        swatch_row->addWidget(swatch);
    }

    swatch_row->addSpacing(12);

    QPushButton* custom = new QPushButton("Custom...", card);
    QPushButton* reset  = new QPushButton("Reset", card);

    custom->setCursor(Qt::PointingHandCursor);
    reset->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(reset, "ghost");

    connect(custom, &QPushButton::clicked, this, [this]()
    {
        QColor chosen = QColorDialog::getColor(TrapShackTheme::Get()->Accent(), this, "Pick an accent colour");

        if(chosen.isValid())
        {
            follow_toggle->setChecked(false);
            TrapShackTheme::Get()->SetAccent(chosen);
        }
    });

    connect(reset, &QPushButton::clicked, this, [this]()
    {
        follow_toggle->setChecked(false);
        TrapShackTheme::Get()->SetAccent(TrapShackTheme::DefaultAccent());
    });

    swatch_row->addWidget(custom);
    swatch_row->addWidget(reset);
    swatch_row->addStretch(1);

    layout->addLayout(swatch_row);

    layout->addSpacing(6);
    layout->addWidget(TrapShackUi::MakeDivider(card));

    follow_toggle = new TrapShackToggle();
    follow_toggle->setChecked(TrapShackLightingPage::AccentFollowsLighting());

    connect(follow_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        window->LightingPage()->SetAccentFollowsLighting(checked);
    });

    layout->addWidget(MakeSettingRow("Match the app to my lighting",
        "The accent colour follows the colour you pick for your devices.", follow_toggle));

    /*-----------------------------------------------------*\
    | How the app itself is drawn (not the Windows "GPU     |
    | scheduling" setting, which this never touches)        |
    \*-----------------------------------------------------*/
    layout->addSpacing(6);
    layout->addWidget(TrapShackUi::MakeDivider(card));

    TrapShackToggle* gpu_toggle = new TrapShackToggle();
    gpu_toggle->setChecked(!TrapShackTheme::Settings()->value("ui/software", false).toBool());
    connect(gpu_toggle, &QAbstractButton::toggled, this, [](bool checked)
    {
        TrapShackTheme::Settings()->setValue("ui/software", !checked);
    });

    layout->addWidget(MakeSettingRow("Draw the app with the graphics card",
        "Smoother animations. Turn off to draw with the CPU only (uses no GPU at all). Applies the next time the app opens.", gpu_toggle));

    TrapShackToggle* modern_toggle = new TrapShackToggle();
    modern_toggle->setChecked(!TrapShackTheme::Settings()->value("ui/classic", false).toBool());
    connect(modern_toggle, &QAbstractButton::toggled, this, [](bool checked)
    {
        TrapShackTheme::Settings()->setValue("ui/classic", !checked);
    });

    layout->addWidget(MakeSettingRow("Use the new look",
        "Turn off to go back to the previous layout. Applies the next time the app opens.", modern_toggle));

#ifdef _WIN32
    TrapShackToggle* titlebar_toggle = new TrapShackToggle();
    titlebar_toggle->setChecked(!TrapShackTheme::Settings()->value("ui/system_titlebar", false).toBool());
    connect(titlebar_toggle, &QAbstractButton::toggled, this, [](bool checked)
    {
        TrapShackTheme::Settings()->setValue("ui/system_titlebar", !checked);
    });

    layout->addWidget(MakeSettingRow("TrapShack title bar",
        "The app draws its own title bar to match. Turn off to use the standard Windows one. Applies the next time the app opens.", titlebar_toggle));
#endif

    return(card);
}

void TrapShackSettingsPage::RefreshAccentSwatches()
{
    QColor accent = TrapShackTheme::Get()->Accent();

    for(TrapShackSwatch* swatch : accent_swatches)
    {
        swatch->setChecked(swatch->SwatchColor().rgb() == accent.rgb());
    }
}

/*---------------------------------------------------------*\
| Startup & background                                      |
\*---------------------------------------------------------*/
QWidget* TrapShackSettingsPage::BuildStartupCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 16);
    layout->setSpacing(0);

    layout->addWidget(TrapShackUi::MakeCardHeading("Startup & background", card));
    layout->addSpacing(4);

    /*-----------------------------------------------------*\
    | Background service                                    |
    \*-----------------------------------------------------*/
    service_toggle = new TrapShackToggle();

    QWidget* service_row = MakeSettingRow("Restore lighting at startup",
        "Runs a tiny background service that puts your lighting back when the PC starts and after sleep, "
        "without opening the app. It also unlocks motherboard and RAM lighting. Windows will ask for permission once.",
        service_toggle);

    layout->addWidget(service_row);

    QHBoxLayout* status_row = new QHBoxLayout();
    status_row->setContentsMargins(0, 0, 0, 10);
    status_row->setSpacing(8);

    /*-----------------------------------------------------*\
    | Status is plain text: the toggle already shows on/off |
    \*-----------------------------------------------------*/
    service_dot = new QLabel(card);
    service_dot->hide();

    service_status = TrapShackUi::MakeLabel("", "Hint", card);
    service_status->setWordWrap(true);

    status_row->addWidget(service_status, 1);
    layout->addLayout(status_row);

    connect(service_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        if(checked != window->ServiceInstalled())
        {
            service_toggle->setEnabled(false);
            service_status->setText(checked ? "Waiting for Windows permission to install the service..."
                                            : "Waiting for Windows permission to remove the service...");
            window->SetServiceEnabled(checked);
        }
    });

    if(!window->ServiceSupported())
    {
        service_row->setVisible(false);
        service_status->setVisible(false);
    }
    else
    {
        layout->addWidget(TrapShackUi::MakeDivider(card));
    }

    /*-----------------------------------------------------*\
    | Open at sign-in                                       |
    \*-----------------------------------------------------*/
    login_toggle = new TrapShackToggle();
    login_toggle->setChecked(window->LaunchAtLogin());

    connect(login_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        window->SetLaunchAtLogin(checked);
    });

    layout->addWidget(MakeSettingRow("Open TrapShack RGB when I sign in",
        "Starts quietly in the tray. Not needed with the background service on: it keeps your lighting and fans running with the app closed, using far less memory.", login_toggle));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    /*-----------------------------------------------------*\
    | Tray                                                  |
    \*-----------------------------------------------------*/
    tray_toggle = new TrapShackToggle();
    tray_toggle->setChecked(window->KeepInTray());

    connect(tray_toggle, &QAbstractButton::toggled, this, [this](bool checked)
    {
        window->SetKeepInTray(checked);
    });

    layout->addWidget(MakeSettingRow("Keep running in the tray when closed",
        "The close button hides the window instead of exiting, so quick colours stay one click away. Off is lighter: the background service keeps everything running.", tray_toggle));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    /*-----------------------------------------------------*\
    | Setup guide                                           |
    \*-----------------------------------------------------*/
    QPushButton* guide = new QPushButton("Open", card);
    guide->setCursor(Qt::PointingHandCursor);
    connect(guide, &QPushButton::clicked, this, [this]() { window->ShowSetup(); });

    layout->addWidget(MakeSettingRow("Setup guide",
        "The quick welcome from your first start: devices, a colour, fans and anything in the way.", guide));


    return(card);
}

void TrapShackSettingsPage::RefreshServiceRow()
{
    /*-----------------------------------------------------*\
    | Start-up options can change behind our back (lean     |
    | default)                                              |
    \*-----------------------------------------------------*/
    for(std::pair<TrapShackToggle*, bool> row : { std::make_pair(login_toggle, window->LaunchAtLogin()), std::make_pair(tray_toggle, window->KeepInTray()) })
    {
        if(row.first != nullptr && row.first->isChecked() != row.second)
        {
            row.first->blockSignals(true);
            row.first->setChecked(row.second);
            row.first->blockSignals(false);
        }
    }

    if((service_toggle == nullptr) || !window->ServiceSupported())
    {
        return;
    }

    if(window->ServiceBusy())
    {
        service_toggle->setEnabled(false);
        return;
    }

    bool        installed   = window->ServiceInstalled();
    bool        connected   = window->IsServiceMode();
    QString     state;
    QString     text;

    service_toggle->blockSignals(true);
    service_toggle->setChecked(installed);
    service_toggle->setEnabled(true);
    service_toggle->blockSignals(false);

    if(connected)
    {
        state   = "on";
        text    = "Running. Your lighting is restored at startup and after sleep.";
    }
    else if(installed)
    {
        state   = "warn";
        text    = "Installed but not running. It will start with Windows next time.";
    }
    else
    {
        state   = "off";
        text    = "Off. Lighting is only restored while the app is open.";
    }

    service_dot->setProperty("state", state);
    service_dot->style()->unpolish(service_dot);
    service_dot->style()->polish(service_dot);
    service_status->setText(text);
}

/*---------------------------------------------------------*\
| Devices & advanced                                        |
\*---------------------------------------------------------*/

/*---------------------------------------------------------*\
| Diagnostics: recent logs, settings and a device summary   |
| copied into one folder on the Desktop, ready to send      |
\*---------------------------------------------------------*/
namespace
{
    void CopyNewest(const QString& from_dir, const QString& to_dir, int count)
    {
        QDir            dir(from_dir);
        QFileInfoList   files = dir.entryInfoList(QDir::Files, QDir::Time);

        QDir().mkpath(to_dir);

        for(int i = 0; (i < files.size()) && (i < count); i++)
        {
            QFile::copy(files[i].absoluteFilePath(), to_dir + "/" + files[i].fileName());
        }
    }

    void CopyConfig(const QString& config_dir, const QString& to_dir)
    {
        if(!QDir(config_dir).exists())
        {
            return;
        }

        QDir().mkpath(to_dir);

        const char* names[] = { "TrapShackRGB.json", "Configuration.json", "fans.json", "fans.log", "fans.log.old" };
        for(const char* name : names)
        {
            QString source = config_dir + "/" + name;
            if(QFile::exists(source))
            {
                QFile::copy(source, to_dir + "/" + name);
            }
        }

        CopyNewest(config_dir + "/logs", to_dir + "/logs", 3);
    }

    QString CollectDiagnostics(const std::vector<RGBController*>& controllers)
    {
        QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        QString folder  = desktop + "/TrapShack RGB diagnostics " + QDateTime::currentDateTime().toString("yyyy-MM-dd hh-mm-ss");

        if(!QDir().mkpath(folder))
        {
            return(QString());
        }

        /*-------------------------------------------------*\
        | The app's own settings, and the background        |
        | service's (kept next to the program)              |
        \*-------------------------------------------------*/
        CopyConfig(QString::fromStdString(ResourceManager::get()->GetConfigurationDirectory().generic_u8string()), folder + "/app");
        CopyConfig(QCoreApplication::applicationDirPath() + "/service_config", folder + "/service");

        QFile summary(folder + "/summary.txt");
        if(summary.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            QTextStream out(&summary);

            out << "TrapShack RGB diagnostics\n";
            out << "Created: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
            out << "System:  " << QSysInfo::prettyProductName() << " (" << QSysInfo::currentCpuArchitecture() << ")\n\n";
            out << "Devices (" << controllers.size() << "):\n";

            for(RGBController* controller : controllers)
            {
                int mode = controller->GetActiveMode();

                out << "  - " << QString::fromStdString(controller->GetName())
                    << "  |  " << QString::fromStdString(controller->GetVendor())
                    << "  |  " << controller->GetLEDCount() << " LEDs, " << controller->GetZoneCount() << " zones"
                    << "  |  mode: " << ((mode >= 0) ? QString::fromStdString(controller->GetModeName((unsigned int)mode)) : QString("-"))
                    << "  |  " << QString::fromStdString(controller->GetLocation()) << "\n";
            }
        }

        return(folder);
    }
}

QWidget* TrapShackSettingsPage::BuildDevicesCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    layout  = new QVBoxLayout(card);

    layout->setContentsMargins(24, 22, 24, 16);
    layout->setSpacing(0);

    layout->addWidget(TrapShackUi::MakeCardHeading("Devices & advanced", card));
    layout->addSpacing(4);

    auto make_button = [this](const QString& text, std::function<void()> action)
    {
        QPushButton* button = new QPushButton(text);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumWidth(150);
        connect(button, &QPushButton::clicked, this, [action]() { action(); });
        return(button);
    };

    layout->addWidget(MakeSettingRow("Rescan devices",
        "Devices are found automatically when TrapShack RGB starts and when you plug them in. "
        "Use this only if something you just connected did not show up.",
        make_button("Rescan", [this]() { window->RescanDevices(); })));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    layout->addWidget(MakeSettingRow("Network and manual devices",
        "Smart lights and LED controllers on your network or on a serial port (Philips Hue, Nanoleaf, WLED, E1.31 and more).",
        make_button("Set up", [this]() { window->OpenAdvancedPage(TrapShackWindow::ADVANCED_MANUAL_DEVICES); })));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    layout->addWidget(MakeSettingRow("Supported device list",
        "See every device family TrapShack RGB knows, and switch off any you never want it to touch.",
        make_button("Open list", [this]() { window->OpenAdvancedPage(TrapShackWindow::ADVANCED_SUPPORTED_DEVICES); })));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    layout->addWidget(MakeSettingRow("Engine settings",
        "Detection, driver and logging options for troubleshooting. Most people never need these.",
        make_button("Open", [this]() { window->OpenAdvancedPage(TrapShackWindow::ADVANCED_ENGINE); })));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    layout->addWidget(MakeSettingRow("Log",
        "What the engine is doing right now. Handy when a device is not behaving.",
        make_button("View log", [this]() { window->OpenAdvancedPage(TrapShackWindow::ADVANCED_LOG); })));

    layout->addWidget(TrapShackUi::MakeDivider(card));

    layout->addWidget(MakeSettingRow("Collect diagnostics",
        "Puts recent logs, your device list and settings in one folder on your Desktop, ready to send if you need help.",
        make_button("Collect", [this]()
        {
            QString folder = CollectDiagnostics(window->Controllers());

            if(!folder.isEmpty())
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
            }
        })));

    return(card);
}

QString TrapShackSettingsPage::CollectDiagnosticsNow(const std::vector<RGBController*>& controllers)
{
    return(CollectDiagnostics(controllers));
}

void TrapShackSettingsPage::TurnOffServices(const QStringList& services)
{
#ifdef _WIN32
    std::wstring args = L"--disable-conflicts " + services.join(",").toStdWString();
    std::thread([this, args]()
    {
        TrapShackService::RunElevated(args);
        QMetaObject::invokeMethod(this, [this]()
        {
            RefreshConflicts();
            window->RescanDevices();
        }, Qt::QueuedConnection);
    }).detach();
#else
    (void)services;
#endif
}

/*---------------------------------------------------------*\
| About                                                     |
\*---------------------------------------------------------*/
QWidget* TrapShackSettingsPage::BuildAboutCard()
{
    QFrame*         card    = TrapShackUi::MakeCard(this);
    QVBoxLayout*    outer   = new QVBoxLayout(card);
    QHBoxLayout*    layout  = new QHBoxLayout();

    outer->setContentsMargins(24, 22, 24, 16);
    outer->setSpacing(0);
    layout->setSpacing(18);

    QLabel* logo = new QLabel(card);
    logo->setFixedSize(72, 72);
    logo->setPixmap(TrapShackUi::LoadLogo(72, devicePixelRatioF(), false));

    QVBoxLayout* texts = new QVBoxLayout();
    texts->setSpacing(4);

    QLabel* name = new QLabel(card);
    name->setTextFormat(Qt::RichText);
    name->setText(TrapShackUi::WordmarkMarkup(22));

    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, name, [name](const QColor&)
    {
        name->setText(TrapShackUi::WordmarkMarkup(22));
    });

    QString version = TrapShackUpdater::CurrentVersion();
    QLabel* tagline = TrapShackUi::MakeLabel(QString("One app for all your RGB.  ·  %1")
                                                 .arg(version == "0" ? QString("Development build") : QString("Version ") + version),
                                             "CardText", card);
    QLabel* license = TrapShackUi::MakeLabel("Free software, licensed under the GNU General Public License v2 or later.", "Hint", card);

    texts->addStretch(1);
    texts->addWidget(name);
    texts->addWidget(tagline);
    texts->addWidget(license);
    texts->addStretch(1);

    layout->addWidget(logo);
    layout->addLayout(texts, 1);

    outer->addLayout(layout);

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Updates: where things stand, and one button that      |
    | always does the obvious next thing                    |
    \*-----------------------------------------------------*/
    outer->addSpacing(14);
    outer->addWidget(TrapShackUi::MakeDivider(card));

    QPushButton* update_button = new QPushButton("Check for updates", card);
    update_button->setCursor(Qt::PointingHandCursor);

    QLabel* update_title = nullptr;
    QWidget* update_row  = MakeSettingRow("Updates", "New versions install in about a minute.", update_button);
    for(QLabel* label : update_row->findChildren<QLabel*>())
    {
        if(label->text() == "Updates") update_title = label;
    }
    QLabel* update_status = nullptr;
    for(QLabel* label : update_row->findChildren<QLabel*>())
    {
        if(label != update_title) update_status = label;
    }
    outer->addWidget(update_row);

    auto refresh = [this, update_button, update_status]()
    {
        QDateTime last = TrapShackTheme::Settings()->value("updates/last_check").toDateTime();
        QString   when;
        if(last.isValid())
        {
            qint64 minutes = last.secsTo(QDateTime::currentDateTimeUtc()) / 60;
            when = (minutes < 1) ? QString("just now") : (minutes < 60) ? QString("%1 min ago").arg(minutes)
                 : (minutes < 1440) ? QString("%1 h ago").arg(minutes / 60) : last.toLocalTime().toString("d MMM");
        }

        QString text;
        QString button = "Check for updates";
        bool    enabled = true;

        switch(window->GetUpdateState())
        {
            case TrapShackWindow::UPDATE_CHECKING:
                text = "Checking for a new version...";
                enabled = false;
                break;
            case TrapShackWindow::UPDATE_AVAILABLE:
                text   = QString("TrapShack RGB %1 is ready to install.").arg(window->UpdateVersion());
                button = "See what's new";
                break;
            case TrapShackWindow::UPDATE_CURRENT:
                text = QString("You're on the latest version%1.").arg(when.isEmpty() ? QString() : "  ·  checked " + when);
                break;
            case TrapShackWindow::UPDATE_FAILED:
                text = QString("Couldn't check: %1.").arg(window->UpdateError());
                break;
            default:
                text = when.isEmpty() ? QString("New versions install in about a minute and keep all your settings.")
                                      : QString("Last checked %1.").arg(when);
                break;
        }

        if(update_status) update_status->setText(text);
        update_button->setText(button);
        update_button->setEnabled(enabled);
        TrapShackUi::SetVariant(update_button, window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE ? "primary" : "");
    };

    connect(window, &TrapShackWindow::UpdateStateChanged, update_button, refresh);
    connect(update_button, &QPushButton::clicked, this, [this]()
    {
        if(window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE) window->ShowUpdate();
        else                                                              window->CheckForUpdates(true);
    });
    refresh();

    outer->addWidget(TrapShackUi::MakeDivider(card));

    TrapShackToggle* updates_toggle = new TrapShackToggle();
    updates_toggle->setChecked(TrapShackTheme::Settings()->value("updates/auto", true).toBool());
    connect(updates_toggle, &QAbstractButton::toggled, this, [](bool checked)
    {
        TrapShackTheme::Settings()->setValue("updates/auto", checked);
    });

    outer->addWidget(MakeSettingRow("Check when the app opens",
        "Shows what's new and asks before installing. Nothing downloads on its own.", updates_toggle));
#endif

    return(card);
}
