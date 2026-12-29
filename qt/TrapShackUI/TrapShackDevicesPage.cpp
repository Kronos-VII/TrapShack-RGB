/*---------------------------------------------------------*\
| TrapShackDevicesPage.cpp                                  |
|                                                           |
|   Device list and per-device controls                     |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackDevicesPage.h"
#include "TrapShackBridge.h"
#include "TrapShackConflicts.h"
#include "TrapShackNames.h"
#include <QInputDialog>
#include "TrapShackLighting.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"

#include "TrapShackRGBDevicePage.h"
#include "TrapShackDeviceView.h"
#include "TrapShackRGBDeviceInfoPage.h"
#include "TrapShackRGBFont.h"
#include "TrapShackPairingDialog.h"
#include "TrapShackSmartLightsDialog.h"
#include "TrapShackReliability.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#ifdef _WIN32
#include "TrapShackHealth.h"
#include "TrapShackService.h"
#endif
#include <functional>
#include <thread>
#include "TrapShackLightingPage.h"
#include <QTimer>
#include <QDesktopServices>
#include <QSettings>
#include <QUrl>

#include <QDialog>
#include <QEvent>
#include <QShowEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

TrapShackDevicesPage::TrapShackDevicesPage(TrapShackWindow* parent_window) : QWidget(parent_window)
{
    window = parent_window;

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    views = new QStackedWidget(this);
    views->addWidget(BuildListView());
    views->addWidget(BuildDetailView());

    layout->addWidget(views);

    connect(window, &TrapShackWindow::DevicesChanged,        this, &TrapShackDevicesPage::onDevicesChanged);
    connect(window, &TrapShackWindow::DetectionStateChanged, this, &TrapShackDevicesPage::onDetectionStateChanged);
}

/*---------------------------------------------------------*\
| List view                                                 |
\*---------------------------------------------------------*/
QWidget* TrapShackDevicesPage::BuildListView()
{
    QWidget*        page    = new QWidget(this);
    QVBoxLayout*    body    = TrapShackUi::MakeScrollPage(page);
    QHBoxLayout*    header  = TrapShackUi::MakePageHeader(body, "Devices",
                                "Everything TrapShack RGB found on this PC. Open a device for its own effects, color and LED counts.");

    /*-----------------------------------------------------*\
    | The count already shows on the Devices tab badge and  |
    | in the sidebar, so it isn't repeated here             |
    \*-----------------------------------------------------*/
    count_label = TrapShackUi::MakeLabel("", "Hint", page);
    count_label->hide();

    QPushButton* rescan = new QPushButton("Rescan", page);
    rescan->setToolTip("Look for devices again (only needed if you plugged something in that did not show up)");
    rescan->setCursor(Qt::PointingHandCursor);
    connect(rescan, &QPushButton::clicked, this, [this]() { window->RescanDevices(); });

    pair_button = new QPushButton("Wireless pairing", page);
    pair_button->setToolTip("Pair Lian Li wireless fans and Strimers to this PC");
    pair_button->setCursor(Qt::PointingHandCursor);
    pair_button->setVisible(false);
    connect(pair_button, &QPushButton::clicked, this, &TrapShackDevicesPage::ShowPairing);
    header->addWidget(pair_button, 0, Qt::AlignBottom);

    QPushButton* smart = new QPushButton("Smart lights", page);
    smart->setToolTip("WLED, Philips Hue, Nanoleaf and other lights on your network");
    smart->setCursor(Qt::PointingHandCursor);
    connect(smart, &QPushButton::clicked, this, &TrapShackDevicesPage::ShowSmartLights);
    header->addWidget(smart, 0, Qt::AlignBottom);
    header->addWidget(rescan, 0, Qt::AlignBottom);

    /*-----------------------------------------------------*\
    | Detection progress                                    |
    \*-----------------------------------------------------*/
    QHBoxLayout* progress_row = new QHBoxLayout();
    progress_row->setSpacing(12);

    detection_label = TrapShackUi::MakeLabel("Looking for devices…", "Hint", page);
    detection_bar   = new QProgressBar(page);
    detection_bar->setRange(0, 100);
    detection_bar->setFixedHeight(6);
    detection_bar->setTextVisible(false);

    progress_row->addWidget(detection_label);
    progress_row->addWidget(detection_bar, 1);
    body->addLayout(progress_row);

    detection_label->setVisible(false);
    detection_bar->setVisible(false);

    /*-----------------------------------------------------*\
    | Notice (only shown when something needs attention)    |
    \*-----------------------------------------------------*/
    notice = new QFrame(page);
    notice->setObjectName("HealthBanner");
    notice_layout = new QVBoxLayout(notice);
    notice_layout->setContentsMargins(16, 10, 16, 10);
    notice_layout->setSpacing(0);
    notice->setVisible(false);
    body->addWidget(notice);

    /*-----------------------------------------------------*\
    | Cards                                                 |
    \*-----------------------------------------------------*/
    cards_container = new QWidget(page);
    cards_grid      = new QGridLayout(cards_container);
    cards_grid->setContentsMargins(0, 0, 0, 0);
    cards_grid->setHorizontalSpacing(14);
    cards_grid->setVerticalSpacing(14);
    cards_container->installEventFilter(this);

    body->addWidget(cards_container);

    /*-----------------------------------------------------*\
    | Empty state                                           |
    \*-----------------------------------------------------*/
    QFrame*         empty           = TrapShackUi::MakeCard(page);
    QVBoxLayout*    empty_layout    = new QVBoxLayout(empty);

    empty_layout->setContentsMargins(32, 30, 32, 30);
    empty_layout->setSpacing(10);

    QLabel* empty_icon = new QLabel(empty);
    QFont   icon_font  = TrapShackRGBFont::GetFont();
    icon_font.setPixelSize(34);
    empty_icon->setFont(icon_font);
    empty_icon->setText(TrapShackRGBFont::icon(TrapShackRGBFont::controller));
    empty_icon->setStyleSheet(QString("color: %1;").arg(TrapShackTheme::TextMuted().name()));

    QLabel* empty_title = TrapShackUi::MakeLabel("No devices found yet", "CardTitle", empty);
    QLabel* empty_text  = TrapShackUi::MakeLabel(
        "Keyboards, mice, headsets, coolers and LED controllers on USB are picked up automatically. "
        "Motherboard, RAM and some graphics card lighting needs the background service, turn on "
        "\"Restore lighting at startup\" in Settings and they will appear here.", "CardText", empty);
    empty_text->setWordWrap(true);

    QHBoxLayout*    empty_buttons   = new QHBoxLayout();
    QPushButton*    open_settings   = new QPushButton("Open Settings", empty);
    QPushButton*    empty_rescan    = new QPushButton("Rescan", empty);

    TrapShackUi::SetVariant(open_settings, "primary");
    open_settings->setCursor(Qt::PointingHandCursor);
    empty_rescan->setCursor(Qt::PointingHandCursor);

    connect(open_settings, &QPushButton::clicked, this, [this]() { window->NavigateTo(TrapShackWindow::PAGE_SETTINGS); });
    connect(empty_rescan,  &QPushButton::clicked, this, [this]() { window->RescanDevices(); });

    empty_buttons->addWidget(open_settings);
    empty_buttons->addWidget(empty_rescan);
    empty_buttons->addStretch(1);

    empty_layout->addWidget(empty_icon);
    empty_layout->addWidget(empty_title);
    empty_layout->addWidget(empty_text);
    empty_layout->addSpacing(6);
    empty_layout->addLayout(empty_buttons);

    empty_state = empty;
    empty_state->setVisible(false);
    body->addWidget(empty_state);

    body->addStretch(1);

    return(page);
}

/*---------------------------------------------------------*\
| Detail view                                               |
\*---------------------------------------------------------*/
QWidget* TrapShackDevicesPage::BuildDetailView()
{
    QWidget*        page    = new QWidget(this);
    QVBoxLayout*    layout  = new QVBoxLayout(page);

    page->setObjectName("DetailPage");
    layout->setContentsMargins(36, 22, 36, 24);
    layout->setSpacing(14);

    /*-----------------------------------------------------*\
    | Top bar                                               |
    \*-----------------------------------------------------*/
    QHBoxLayout*    top     = new QHBoxLayout();
    QPushButton*    back    = new QPushButton(QString::fromUtf8("‹  All devices"), page);
    QPushButton*    info    = new QPushButton("Device info", page);
    QPushButton*    rename  = new QPushButton("Rename", page);

    TrapShackUi::SetVariant(back, "ghost");
    back->setCursor(Qt::PointingHandCursor);
    info->setCursor(Qt::PointingHandCursor);
    rename->setCursor(Qt::PointingHandCursor);

    connect(back, &QPushButton::clicked, this, [this]() { CloseDevice(); emit BackToList(); });
    connect(info, &QPushButton::clicked, this, [this]() { ShowDeviceInfo(); });
    connect(rename, &QPushButton::clicked, this, [this]() { RenameDevice(); });

    top->addWidget(back);
    top->addStretch(1);
    top->addWidget(rename);
    top->addWidget(info);
    layout->addLayout(top);

    detail_title    = TrapShackUi::MakeLabel("", "PageTitle", page);
    detail_subtitle = TrapShackUi::MakeLabel("", "PageSubtitle", page);
    detail_subtitle->setWordWrap(true);

    layout->addWidget(detail_title);
    layout->addWidget(detail_subtitle);

    /*-----------------------------------------------------*\
    | The device's own controls, scrollable                 |
    \*-----------------------------------------------------*/
    QScrollArea*    scroll      = new QScrollArea(page);
    QWidget*        host        = new QWidget(scroll);

    scroll->setObjectName("DetailScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(host);
    host->setObjectName("DetailHost");

    detail_host = new QVBoxLayout(host);
    detail_host->setContentsMargins(0, 6, 6, 6);

    layout->addWidget(scroll, 1);

    return(page);
}

/*---------------------------------------------------------*\
| Cards                                                     |
\*---------------------------------------------------------*/
static QColor CurrentColor(RGBController* controller)
{
    if(controller->GetModeCount() == 0)
    {
        return(QColor());
    }

    int             mode        = controller->GetActiveMode();
    unsigned int    color_mode  = controller->GetModeColorMode((unsigned int)mode);
    RGBColor        color       = 0;

    if((color_mode == MODE_COLORS_PER_LED) && (controller->GetLEDCount() > 0))
    {
        /*-------------------------------------------------*\
        | The brightest of the first LEDs: LED 0 is often   |
        | an unused header that stays dark                  |
        \*-------------------------------------------------*/
        unsigned int count = qMin(controller->GetLEDCount(), 64u);
        int          best  = -1;

        for(unsigned int i = 0; i < count; i++)
        {
            RGBColor c     = controller->GetColor(i);
            int      level = RGBGetRValue(c) + RGBGetGValue(c) + RGBGetBValue(c);

            if(level > best)
            {
                best  = level;
                color = c;
            }
        }
    }
    else if((color_mode == MODE_COLORS_MODE_SPECIFIC) && (controller->GetModeColorsCount((unsigned int)mode) > 0))
    {
        color = controller->GetModeColor((unsigned int)mode, 0);
    }
    else
    {
        return(QColor());
    }

    return(QColor(RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color)));
}

void TrapShackDevicesPage::RebuildCards()
{
    for(TrapShackDeviceCard* card : cards)
    {
        cards_grid->removeWidget(card);
        delete card;
    }

    cards.clear();
    card_controllers.clear();
    card_columns = 0;

    std::vector<RGBController*> controllers = window->Controllers();

    for(RGBController* controller : controllers)
    {
        QString vendor      = QString::fromStdString(controller->GetVendor());
        QString type        = QString::fromStdString(RGBController::DeviceTypeToString(controller->GetDeviceType()));
        QString subtitle    = vendor.isEmpty() ? type : QString("%1  ·  %2").arg(vendor, type);
        QString mode_name   = (controller->GetModeCount() > 0) ? QString::fromStdString(controller->GetModeName((unsigned int)controller->GetActiveMode())) : QString("No modes");
        QString detail      = QString("%1 LED%2  ·  %3").arg(controller->GetLEDCount()).arg(controller->GetLEDCount() == 1 ? QString() : QString("s")).arg(mode_name);

        TrapShackDeviceCard* card = new TrapShackDeviceCard(TrapShackRGBFont::GetIconIDFromDeviceType(controller->GetDeviceType()),
                                                            TrapShackNames::Name(controller),
                                                            subtitle, detail, cards_container);

        card->SetSwatch(CurrentColor(controller));

        connect(card, &QAbstractButton::clicked, this, [this, controller]()
        {
            OpenDevice(controller);
        });

        cards.append(card);
        card_controllers.append(controller);
    }

    RelayoutCards();

    std::size_t count = controllers.size();

    count_label->setText(count == 0 ? QString() : QString("%1 device%2").arg(count).arg(count == 1 ? QString() : QString("s")));
    empty_state->setVisible((count == 0) && !window->IsDetecting());
}

void TrapShackDevicesPage::RelayoutCards()
{
    int width   = (std::max)(1, cards_container->width());
    int columns = (std::max)(1, (std::min)(3, (width + 14) / (300 + 14)));

    if(columns == card_columns)
    {
        return;
    }

    card_columns = columns;

    for(TrapShackDeviceCard* card : cards)
    {
        cards_grid->removeWidget(card);
    }

    for(int index = 0; index < cards.size(); index++)
    {
        cards_grid->addWidget(cards[index], index / columns, index % columns);
    }

    for(int column = 0; column < 3; column++)
    {
        cards_grid->setColumnStretch(column, (column < columns) ? 1 : 0);
    }
}

void TrapShackDevicesPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    UpdateNotice();
}

bool TrapShackDevicesPage::eventFilter(QObject* watched, QEvent* event)
{
    if((watched == cards_container) && (event->type() == QEvent::Resize))
    {
        RelayoutCards();
    }

    return(QWidget::eventFilter(watched, event));
}

/*---------------------------------------------------------*\
| Detail                                                    |
\*---------------------------------------------------------*/
void TrapShackDevicesPage::UpdateDetailTitle()
{
    if(open_controller == nullptr)
    {
        return;
    }

    QString vendor = QString::fromStdString(open_controller->GetVendor());
    QString type   = QString::fromStdString(RGBController::DeviceTypeToString(open_controller->GetDeviceType()));
    QStringList parts;

    /*-----------------------------------------------------*\
    | Renamed: keep the real model visible underneath       |
    \*-----------------------------------------------------*/
    if(TrapShackNames::HasCustomName(open_controller))
    {
        parts << TrapShackNames::OriginalName(open_controller);
    }
    else if(!vendor.isEmpty())
    {
        parts << vendor;
    }

    parts << type;

    detail_title->setText(TrapShackNames::Name(open_controller));
    detail_subtitle->setText(parts.join(QString::fromUtf8("  ·  ")));
}

void TrapShackDevicesPage::RenameDevice()
{
    if(open_controller == nullptr)
    {
        return;
    }

    bool    ok   = false;
    QString name = QInputDialog::getText(this, "Rename device",
                                         QString("A name you'll recognize, like \"Front fans\" or \"RAM\". Leave it empty to use \"%1\".")
                                             .arg(TrapShackNames::OriginalName(open_controller)),
                                         QLineEdit::Normal, TrapShackNames::Name(open_controller), &ok);

    if(!ok)
    {
        return;
    }

    TrapShackNames::SetName(open_controller, name);
    UpdateDetailTitle();

    /*-----------------------------------------------------*\
    | Every page shows the new name                         |
    \*-----------------------------------------------------*/
    emit window->DevicesChanged();
}

void TrapShackDevicesPage::OpenDevice(RGBController* controller)
{
    CloseDevice();

    open_controller = controller;

    QString vendor = QString::fromStdString(controller->GetVendor());
    QString type   = QString::fromStdString(RGBController::DeviceTypeToString(controller->GetDeviceType()));

    UpdateDetailTitle();

    device_view = new TrapShackDeviceView(controller);

    /*-----------------------------------------------------*\
    | "Use this colour on every device" goes through the    |
    | Lighting page so the sync engine and saved startup    |
    | lighting stay in step                                 |
    \*-----------------------------------------------------*/
    connect(device_view, &TrapShackDeviceView::ApplyColorEverywhere, this, [this](const QColor& color)
    {
        window->LightingPage()->ApplyStaticToAll(color);
    });

    connect(device_view, &TrapShackDeviceView::LightingChanged, this, [this]()
    {
        window->MarkLightingDirty();
        window->ScheduleBootSave();
    });

    /*-----------------------------------------------------*\
    | Queued: the editor reopens this page afterwards, which |
    | deletes the view whose button was just clicked        |
    \*-----------------------------------------------------*/
    connect(device_view, &TrapShackDeviceView::AdvancedRequested, this, [this]()
    {
        ShowAdvancedControls();
    }, Qt::QueuedConnection);

    detail_host->addWidget(device_view);

    views->setCurrentIndex(1);

    emit DeviceOpened();
}

/*---------------------------------------------------------*\
| Full editor (single LEDs, zones, every device option) in  |
| its own window                                            |
\*---------------------------------------------------------*/
void TrapShackDevicesPage::ShowAdvancedControls()
{
    RGBController* controller = open_controller;

    if(controller == nullptr)
    {
        return;
    }

    TrapShackRGBDevicePage* page = new TrapShackRGBDevicePage(controller);

    /*-----------------------------------------------------*\
    | The editor works on the device itself, so the main    |
    | look leaves it alone meanwhile. Nothing changed in    |
    | there: it follows again. A moving effect may still    |
    | draw a last frame, so how it was is read a bit later  |
    \*-----------------------------------------------------*/
    const QString key      = QString::fromStdString(TrapShackLighting::ControllerKey(controller));
    const bool    followed = window->LightingPage()->DeviceIncluded(key);

    window->LightingPage()->TakeOwn(controller);
    before_editor.clear();
    QTimer::singleShot(500, this, [this, controller]()
    {
        if(open_controller == controller)
        {
            before_editor = TrapShackKept::Of(controller);
        }
    });

    connect(page, &TrapShackRGBDevicePage::SetAllDevices, this, [this, key](unsigned char red, unsigned char green, unsigned char blue)
    {
        window->LightingPage()->ApplyStaticToAll(QColor(red, green, blue));
        window->LightingPage()->SetDeviceIncluded(key, true);
    });

    connect(page, &TrapShackRGBDevicePage::RefreshList, this, [this]()
    {
        QMetaObject::invokeMethod(window, "onDeviceListUpdated", Qt::QueuedConnection);
    });

    page->ShowDeviceView();

    /*-----------------------------------------------------*\
    | Afterwards, show what changed in there on the device  |
    | page                                                  |
    \*-----------------------------------------------------*/
    window->ShowPanel(QString("%1 · Advanced").arg(TrapShackNames::Name(controller)), page, [this, controller, key, followed]()
    {
        window->MarkLightingDirty();
        window->ScheduleBootSave();

        if(open_controller == controller)
        {
            if(followed && (before_editor.empty() || before_editor == TrapShackKept::Of(controller)))
            {
                window->LightingPage()->SetDeviceIncluded(key, true);
            }
            OpenDevice(controller);
        }
    }, "devices-detail");
}

bool TrapShackDevicesPage::OpenDeviceAt(int index)
{
    std::vector<RGBController*> controllers = window->Controllers();

    if((index < 0) || (index >= (int)controllers.size()))
    {
        return(false);
    }

    OpenDevice(controllers[index]);
    return(true);
}

void TrapShackDevicesPage::CloseDevice()
{
    if(device_view != nullptr)
    {
        detail_host->removeWidget(device_view);

        /*-------------------------------------------------*\
        | Delete right away: the page must let go of its    |
        | controller before the controller can go away      |
        \*-------------------------------------------------*/
        delete device_view;
        device_view = nullptr;
    }

    open_controller = nullptr;
    views->setCurrentIndex(0);
}

void TrapShackDevicesPage::ShowPairing()
{
    window->ShowPanel("Lian Li Wireless", new TrapShackPairingDialog(window), [this]() { UpdateNotice(); }, "devices");
}

void TrapShackDevicesPage::ShowSmartLights()
{
    TrapShackSmartLightsDialog::Actions actions;
    actions.devices = [this]() { return(window->Controllers()); };
    actions.rescan  = [this]() { window->RescanDevices(); };
    actions.looking = [this]() { return(window->IsDetecting()); };
    actions.others  = [this]() { window->OpenAdvancedPage(TrapShackWindow::ADVANCED_MANUAL_DEVICES); };

    TrapShackSmartLightsDialog* lights = new TrapShackSmartLightsDialog(actions, window);
    connect(window, &TrapShackWindow::DevicesChanged, lights, &TrapShackSmartLightsDialog::DevicesChanged);
    window->ShowPanel("Smart Lights", lights, nullptr, "devices", false, nullptr, "Strips and room lights take the same colors as your PC");
}

void TrapShackDevicesPage::ShowDeviceInfo()
{
    if(open_controller == nullptr)
    {
        return;
    }

    window->ShowPanel(TrapShackNames::Name(open_controller) + " · Device Info",
                      new TrapShackRGBDeviceInfoPage(open_controller), nullptr, "devices-detail");
}

/*---------------------------------------------------------*\
| Engine events                                             |
\*---------------------------------------------------------*/
void TrapShackDevicesPage::onDevicesChanged()
{
    /*-----------------------------------------------------*\
    | Close the open device if it is no longer there        |
    \*-----------------------------------------------------*/
    if(open_controller != nullptr)
    {
        std::vector<RGBController*> controllers = window->Controllers();

        if(std::find(controllers.begin(), controllers.end(), open_controller) == controllers.end())
        {
            CloseDevice();
        }
    }

    RebuildCards();
    UpdateNotice();
}

void TrapShackDevicesPage::UpdateNotice()
{
    notices.clear();

    SettingsManager*    settings = ResourceManager::get()->GetSettingsManager();

    /*-----------------------------------------------------*\
    | Lian Li wireless (from whichever process owns it)     |
    \*-----------------------------------------------------*/
    nlohmann::json wireless = TrapShackPairingDialog::ReadState();
    bool           receiver = wireless.value("receiver", false);

    /*-----------------------------------------------------*\
    | Other RGB apps that can fight over the lights (the    |
    | ones the user hasn't chosen to ignore)                |
    \*-----------------------------------------------------*/
    {
        QStringList vendors;
        for(RGBController* controller : window->Controllers())
        {
            vendors.append(QString::fromStdString(controller->GetVendor() + " " + controller->GetName()));
        }

        std::vector<TrapShackConflicts::App> apps = TrapShackConflicts::Active(vendors);

        if(!apps.empty())
        {
            QStringList names;
            for(const TrapShackConflicts::App& app : apps) { names.append(app.name); }

            QString text;
            if(apps.size() == 1)
            {
                QString affects = apps[0].affects;
                affects = affects.left(1).toLower() + affects.mid(1);
                text = QString("%1 is running and can change the same lights: %2 Check it, or tell TrapShack to ignore it.").arg(apps[0].name, affects);
            }
            else
            {
                text = QString("%1 are running and can change the same lights. Check them, or tell TrapShack to ignore them.").arg(names.join(", "));
            }

            notices.push_back({ text, "Review", [this]() { window->ShowConflicts(); } });
        }
    }

    if(!wireless.value("status", std::string()).empty() && !TrapShackConflicts::IsIgnored("lconnect"))
    {
        /* The receiver is locked by L-Connect: one click closes it */
        QString status = QString::fromStdString(wireless.value("status", std::string()));
        Notice  locked { status, QString(), nullptr };
        if(status.contains("L-Connect") && window->Bridge() != nullptr)
        {
            locked.action = "Close L-Connect";
            locked.run    = [this]() { window->Bridge()->refreshConflicts(); window->Bridge()->turnOffConflict("lconnect"); };
        }
        notices.push_back(locked);
    }

    pair_button->setVisible(receiver);

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Windows Dynamic Lighting takes over motherboard and   |
    | other lighting controllers, so they stop answering    |
    | any other app                                         |
    \*-----------------------------------------------------*/
    {
        QSettings lighting("HKEY_CURRENT_USER\\Software\\Microsoft\\Lighting", QSettings::NativeFormat);

        if(lighting.value("AmbientLightingEnabled", 0).toInt() == 1)
        {
            notices.push_back({ "Windows Dynamic Lighting is on. It takes control of motherboard and other lighting "
                                "controllers, so some of your lights may ignore TrapShack RGB. Turn off "
                                "\"Use Dynamic Lighting on my devices\" in Windows Settings.",
                                "Open Settings",
                                []() { QDesktopServices::openUrl(QUrl("ms-settings:personalization-lighting")); } });
        }
    }
#endif

    /*-----------------------------------------------------*\
    | Detectors skipped after crashing or freezing          |
    \*-----------------------------------------------------*/
    if(settings != nullptr)
    {
        nlohmann::json safety = settings->GetSettings(TrapShackSafety::SETTINGS_KEY);

        if(safety.is_object() && safety.contains("quarantined") && safety["quarantined"].is_object() && !safety["quarantined"].empty())
        {
            QStringList names;
            bool        froze = false;

            for(nlohmann::json::const_iterator it = safety["quarantined"].begin(); it != safety["quarantined"].end(); ++it)
            {
                names.append(QString::fromStdString(it.key()));
                if(it.value() == "froze")
                {
                    froze = true;
                }
            }

            notices.push_back({ QString("To keep everything else working, TrapShack RGB skipped %1 because it %2 during an earlier scan. "
                                        "That's usually a driver or firmware problem with that device.")
                                    .arg(names.join(", "), froze ? "froze" : "crashed"),
                                "Try Again",
                                [this, settings]()
                                {
                                    nlohmann::json cleared;
                                    cleared["quarantined"] = nlohmann::json::object();
                                    cleared["strikes"]     = nlohmann::json::object();
                                    settings->SetSettings(TrapShackSafety::SETTINGS_KEY, cleared);
                                    settings->SaveSettings();
                                    window->RescanDevices();
                                    UpdateNotice();
                                } });
        }
    }

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Motherboard and RAM lighting health                   |
    \*-----------------------------------------------------*/
    if(settings != nullptr)
    {
        nlohmann::json health = settings->GetSettings(TrapShackHealth::SETTINGS_KEY);

        if(health.is_object())
        {
            bool smbus_failed = health.value("smbus_failed", false);
            bool pawnio_ok    = health.value("pawnio", std::string("installed")) == "installed";

            auto run_elevated = [this](const std::wstring& args)
            {
                std::thread([this, args]()
                {
                    TrapShackService::RunElevated(args);
                    QMetaObject::invokeMethod(this, [this]()
                    {
                        window->RescanDevices();
                        UpdateNotice();
                    }, Qt::QueuedConnection);
                }).detach();
            };

            if(smbus_failed && !pawnio_ok)
            {
                if(health.value("pawnio_bundled", false))
                {
                    notices.push_back({ "Motherboard and RAM lighting needs the PawnIO driver, which isn't installed yet.",
                                        "Install Driver",
                                        [run_elevated]() { run_elevated(L"--install-pawnio"); } });
                }
                else
                {
                    notices.push_back({ "Motherboard and RAM lighting needs the PawnIO driver, which isn't installed. "
                                        "Run the TrapShack RGB installer again with the driver option ticked.", QString(), nullptr });
                }
            }

            if(smbus_failed && pawnio_ok)
            {
                notices.push_back({ "Motherboard and RAM lighting couldn't be reached. Check SMBus isn't turned off in your BIOS, "
                                    "then restart the PC.", QString(), nullptr });
            }


        }
    }
#endif

    /*-----------------------------------------------------*\
    | Rebuild only when something changed                   |
    \*-----------------------------------------------------*/
    QString signature;
    for(const Notice& n : notices)
    {
        signature += n.text + "|" + n.action + "\n";
    }

    if(signature != notice_signature)
    {
        notice_signature = signature;
        emit NoticesChanged();

        while(QLayoutItem* item = notice_layout->takeAt(0))
        {
            if(item->widget() != nullptr)
            {
                item->widget()->deleteLater();
            }
            delete item;
        }

        for(size_t i = 0; i < notices.size(); i++)
        {
            if(i > 0)
            {
                notice_layout->addWidget(TrapShackUi::MakeDivider(notice));
            }

            QWidget*     row        = new QWidget(notice);
            QHBoxLayout* row_layout = new QHBoxLayout(row);
            row_layout->setContentsMargins(0, 6, 0, 6);
            row_layout->setSpacing(16);

            QLabel* mark = new QLabel("!", row);
            mark->setObjectName("HealthMark");
            mark->setFixedSize(24, 24);
            mark->setAlignment(Qt::AlignCenter);
            row_layout->addWidget(mark, 0, Qt::AlignVCenter);

            QLabel* text = TrapShackUi::MakeLabel(notices[i].text, "CardText", row);
            text->setWordWrap(true);
            row_layout->addWidget(text, 1);

            if(!notices[i].action.isEmpty() && notices[i].run)
            {
                QPushButton* button = new QPushButton(notices[i].action, row);
                button->setCursor(Qt::PointingHandCursor);
                std::function<void()> run = notices[i].run;
                connect(button, &QPushButton::clicked, this, [button, run]()
                {
                    button->setEnabled(false);
                    run();
                });
                row_layout->addWidget(button, 0, Qt::AlignVCenter);
            }

            notice_layout->addWidget(row);
        }
    }

    notice->setVisible(!notices.empty());

    /*-----------------------------------------------------*\
    | Re-check every few seconds only while there is a      |
    | problem to clear and the page is on screen            |
    \*-----------------------------------------------------*/
    if(notice_timer == nullptr)
    {
        notice_timer = new QTimer(this);
        notice_timer->setInterval(5000);
        connect(notice_timer, &QTimer::timeout, this, [this]()
        {
            if(isVisible())
            {
                UpdateNotice();
            }
        });
    }

    if(!notices.empty())
    {
        notice_timer->start();
    }
    else
    {
        notice_timer->stop();
    }
}

void TrapShackDevicesPage::onDetectionStateChanged(bool running, int percent, QString text)
{
    detection_bar->setVisible(running);
    detection_label->setVisible(running);

    if(running)
    {
        detection_bar->setValue(percent);
        detection_label->setText(text.isEmpty() ? QString("Looking for devices…") : QString("Looking for devices: %1").arg(text));
        empty_state->setVisible(false);
    }
    else
    {
        empty_state->setVisible(cards.isEmpty());
        UpdateNotice();
    }
}
