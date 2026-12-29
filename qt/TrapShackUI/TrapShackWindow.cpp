/*---------------------------------------------------------*\
| TrapShackWindow.cpp                                       |
|                                                           |
|   Main window of TrapShack RGB                            |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackWindow.h"
#include <QQmlEngine>
#include <QFileInfo>
#include <QQuickItem>
#include <QFile>
#include <QWindow>
#ifdef _WIN32
#include <QtGui/qpa/qplatformwindow_p.h>
#endif
#include <QQmlError>
#include <QQmlContext>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include "TrapShackQuickItems.h"
#include "TrapShackAccessible.h"
#include "TrapShackBridge.h"
#include <QSlider>
#include "TrapShackGlowPreview.h"
#include <QJsonDocument>
#include <QJsonObject>
#include "TrapShackNames.h"
#include "TrapShackFanClient.h"
#include "TrapShackUpdater.h"
#include "TrapShackUpdateDialog.h"
#include "TrapShackTheme.h"
#include "TrapShackWidgets.h"
#include "TrapShackLighting.h"
#include "TrapShackLightingPage.h"
#include "TrapShackEffectsPage.h"
#include "TrapShackFansPage.h"
#include "TrapShackGames.h"
#include "TrapShackGamingView.h"
#include "TrapShackScreens.h"
#include "TrapShackSmokeTest.h"
#include "TrapShackDevicesPage.h"
#include "TrapShackProfilesPage.h"

#include "TrapShackRGBFont.h"
#include "TrapShackRGBSettingsPage.h"
#include "ManualDevicesSettingsPage.h"
#include "TrapShackRGBSupportedDevicesPage.h"
#include "TrapShackRGBLogConsolePage.h"

#include "AutoStart.h"
#include "JsonUtils.h"
#include "LogManager.h"
#include "ProfileManager.h"
#include "ResourceManager.h"
#include "NetworkClient.h"
#include "SettingsManager.h"
#include "StringUtils.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QStackedWidget>
#include <QStyle>
#include <QThread>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>
#include <functional>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#include <windowsx.h>
#include "TrapShackService.h"
#endif

static const char* const MAIN_QML = "qrc:/qml/Main.qml";
static const int REST_AFTER_MS = 5 * 60 * 1000;
static const int AWAY_POLL_MS  = 32 * 1000;      /* just over the 30 s pollFans leaves between two readings nobody sees */

/*---------------------------------------------------------*\
| Engine callbacks: always hop onto the interface thread    |
\*---------------------------------------------------------*/
static void TrapShackResourceManagerCallback(void* this_ptr, unsigned int update_reason)
{
    TrapShackWindow* window = (TrapShackWindow*)this_ptr;

    switch(update_reason)
    {
        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_STARTED:
            QMetaObject::invokeMethod(window, "onDetectionStarted", Qt::QueuedConnection);
            break;

        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_PROGRESS_CHANGED:
            QMetaObject::invokeMethod(window, "onDetectionProgressUpdated", Qt::QueuedConnection);
            break;

        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE:
            QMetaObject::invokeMethod(window, "onDetectionEnded", Qt::QueuedConnection);
            break;

        case RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED:
            /*---------------------------------------------*\
            | Blocking so pages drop their controller       |
            | pointers before old controllers are deleted   |
            \*---------------------------------------------*/
            if(QThread::currentThread() != qApp->thread())
            {
                QMetaObject::invokeMethod(window, "onDeviceListUpdated", Qt::BlockingQueuedConnection);
            }
            else
            {
                QMetaObject::invokeMethod(window, "onDeviceListUpdated", Qt::DirectConnection);
            }
            break;

        default:
            break;
    }
}

static void TrapShackProfileManagerCallback(void* this_ptr, unsigned int update_reason)
{
    TrapShackWindow* window = (TrapShackWindow*)this_ptr;

    switch(update_reason)
    {
        case PROFILEMANAGER_UPDATE_REASON_PROFILE_LIST_UPDATED:
        case PROFILEMANAGER_UPDATE_REASON_ACTIVE_PROFILE_CHANGED:
            QMetaObject::invokeMethod(window, "onProfileListUpdated", Qt::QueuedConnection);
            break;

        default:
            break;
    }
}

static void TrapShackLogManagerCallback(void* this_ptr, unsigned int update_reason, PLogMessage message)
{
    TrapShackWindow* window = (TrapShackWindow*)this_ptr;

    if(update_reason == LOGMANAGER_UPDATE_REASON_SHOW_DIALOG)
    {
        QMetaObject::invokeMethod(window, "onShowDialogMessage", Qt::QueuedConnection, Q_ARG(QString, QString::fromStdString(message->text)));
    }
}

/*---------------------------------------------------------*\
| Single instance (Windows)                                 |
\*---------------------------------------------------------*/
#ifdef _WIN32
static const wchar_t* MAIN_WINDOW_PROPERTY = L"TrapShackRGB.MainWindow";

static UINT ActivateMessage()
{
    static UINT message = RegisterWindowMessageW(L"TrapShackRGB.Activate");
    return(message);
}

static BOOL CALLBACK FindMainWindowProc(HWND hwnd, LPARAM lparam)
{
    if(GetPropW(hwnd, MAIN_WINDOW_PROPERTY) != NULL)
    {
        *((HWND*)lparam) = hwnd;
        return(FALSE);
    }

    return(TRUE);
}
#endif

bool TrapShackWindow::ActivateExistingInstance()
{
#ifdef _WIN32
    static HANDLE instance_mutex = NULL;

    instance_mutex = CreateMutexW(NULL, FALSE, L"Local\\TrapShackRGB.Interface");

    if((instance_mutex != NULL) && (GetLastError() == ERROR_ALREADY_EXISTS))
    {
        HWND existing = NULL;

        EnumWindows(FindMainWindowProc, (LPARAM)&existing);

        if(existing != NULL)
        {
            DWORD process_id = 0;
            GetWindowThreadProcessId(existing, &process_id);
            AllowSetForegroundWindow(process_id);
            PostMessageW(existing, ActivateMessage(), 0, 0);
        }

        return(true);
    }
#endif

    return(false);
}

/* Another window of TrapShack that takes the app's place for now */
void TrapShackWindow::StandIn(QWidget* window)
{
#ifdef _WIN32
    SetPropW((HWND)window->winId(), MAIN_WINDOW_PROPERTY, (HANDLE)1);
    Chrome(window);
#else
    (void)window;
#endif
}

bool TrapShackWindow::AskedToShow(void* message)
{
#ifdef _WIN32
    return(((MSG*)message)->message == ActivateMessage());
#else
    (void)message;
    return(false);
#endif
}

/*---------------------------------------------------------*\
| Boot profile                                              |
\*---------------------------------------------------------*/
const char* TrapShackWindow::BootProfileName()
{
    return("TrapShack Startup Lighting");
}

bool TrapShackWindow::IsBootProfile(const std::string& name)
{
    return(QString::fromStdString(name).compare(BootProfileName(), Qt::CaseInsensitive) == 0);
}

const char* TrapShackWindow::BeforeGameName()
{
    return("TrapShack Before a Game");
}

bool TrapShackWindow::IsHiddenProfile(const std::string& name)
{
    return(IsBootProfile(name) || QString::fromStdString(name).compare(BeforeGameName(), Qt::CaseInsensitive) == 0);
}

/*---------------------------------------------------------*\
| Construction                                              |
\*---------------------------------------------------------*/
TrapShackWindow::TrapShackWindow(QWidget* parent) : QMainWindow(parent)
{
    setObjectName("TrapShackWindow");
    setWindowTitle("TrapShack RGB");

    QIcon window_icon;
    window_icon.addFile(":/images/logo_small.png");
    window_icon.addFile(":/images/logo.png");
    setWindowIcon(window_icon);
    ApplyTintedIcons();

    TrapShackTheme::Get()->ApplyToApplication();
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackWindow::onAccentChanged);

    RegisterSettingsSchemas();

    boot_save_timer.setSingleShot(true);
    boot_save_timer.setInterval(1200);
    connect(&boot_save_timer, &QTimer::timeout, this, &TrapShackWindow::onBootSaveTimer);

    BuildInterface();
    BuildTray();

    /*-----------------------------------------------------*\
    | Engine callbacks                                      |
    \*-----------------------------------------------------*/
    ResourceManager::get()->RegisterResourceManagerCallback(TrapShackResourceManagerCallback, this);
    ResourceManager::get()->GetProfileManager()->RegisterProfileManagerCallback(TrapShackProfileManagerCallback, this);
    LogManager::get()->RegisterLogManagerCallback(TrapShackLogManagerCallback, this);

    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]()
    {
        if(!exiting)
        {
            exiting = true;

            if(lighting_dirty || boot_save_timer.isActive())
            {
                boot_save_timer.stop();
                SaveBootLightingNow();
            }
        }

        TrapShackTheme::Settings()->setValue("window/geometry", saveGeometry());
        TrapShackTheme::Settings()->sync();
    });

    /*-----------------------------------------------------*\
    | Window size: remember the last one, otherwise pick a  |
    | comfortable size in the middle of the screen          |
    \*-----------------------------------------------------*/
    setMinimumSize(860, 600);

    /* Before the size is restored, so the saved size means the same thing */
    SetupCustomFrame();

    if(qEnvironmentVariableIsSet("TRAPSHACK_FRAME_TEST"))
    {
        QTimer::singleShot(4000, this, [this]() { RunFrameTest(); });
    }

    QByteArray geometry = TrapShackTheme::Settings()->value("window/geometry").toByteArray();

    if(geometry.isEmpty() || !restoreGeometry(geometry))
    {
        QScreen* screen = QGuiApplication::primaryScreen();

        if(screen != nullptr)
        {
            QRect available = screen->availableGeometry();
            int   width     = (std::min)(1653, available.width() - 40);
            int   height    = (std::min)(930,  available.height() - 40);

            /* Its place too, not move(): that still counts the title bar this window doesn't have */
            QRect place(0, 0, (std::max)(width, minimumWidth()), (std::max)(height, minimumHeight()));
            place.moveCenter(available.center());
            setGeometry(place);
        }
    }

    /*-----------------------------------------------------*\
    | Initial state.  Detection may already be running (or  |
    | finished) by the time the window exists.              |
    \*-----------------------------------------------------*/
    onDeviceListUpdated();
    onProfileListUpdated();

    unsigned int percent = ResourceManager::get()->GetDetectionPercent();

    if(percent < 100)
    {
        onDetectionStarted();
        onDetectionProgressUpdated();
    }
    else
    {
        onDetectionEnded();
    }

    StandIn(this);

    NavigateTo(PAGE_HOME);

    /* Restarted by itself: on the page it was on */
    const QString before = TrapShackTheme::Settings()->value("window/page").toString();
    TrapShackTheme::Settings()->remove("window/page");
    if(quick != nullptr && !before.isEmpty())
    {
        emit bridge->pageRequested(before);
    }
}

TrapShackWindow::~TrapShackWindow()
{
    delete gaming_view;

#ifdef _WIN32
    RemovePropW((HWND)winId(), MAIN_WINDOW_PROPERTY);
#endif

    ResourceManager::get()->UnregisterResourceManagerCallback(TrapShackResourceManagerCallback, this);
    ResourceManager::get()->GetProfileManager()->UnregisterProfileManagerCallback(TrapShackProfileManagerCallback, this);
    LogManager::get()->UnregisterLogManagerCallback(TrapShackLogManagerCallback, this);
}

/*---------------------------------------------------------*\
| Settings schemas used by the device pages                 |
\*---------------------------------------------------------*/
void TrapShackWindow::RegisterSettingsSchemas()
{
    SettingsManager* settings_manager = ResourceManager::get()->GetSettingsManager();

    json ui_schema;

    ui_schema["hex_format"]["title"]                = QT_TRANSLATE_NOOP("Settings", "Hex Format");
    ui_schema["hex_format"]["type"]                 = "string";
    ui_schema["hex_format"]["description"]          = QT_TRANSLATE_NOOP("Settings", "Select #BBGGRR or #RRGGBB format for hex display and input");
    ui_schema["hex_format"]["enum"][0]              = "BGR";
    ui_schema["hex_format"]["enum"][1]              = "RGB";
    ui_schema["hex_format"]["order"]                = 0;

    ui_schema["show_led_view"]["title"]             = QT_TRANSLATE_NOOP("Settings", "Show LED View by Default");
    ui_schema["show_led_view"]["type"]              = "bool";
    ui_schema["show_led_view"]["order"]             = 1;

    ui_schema["numerical_labels"]["title"]          = QT_TRANSLATE_NOOP("Settings", "Numerical Labels");
    ui_schema["numerical_labels"]["description"]    = QT_TRANSLATE_NOOP("Settings", "Display numerical labels for otherwise non-labeled LEDs in the LED view");
    ui_schema["numerical_labels"]["type"]           = "bool";
    ui_schema["numerical_labels"]["order"]          = 2;

    ui_schema["disable_key_expansion"]["title"]     = QT_TRANSLATE_NOOP("Settings", "Disable Key Expansion");
    ui_schema["disable_key_expansion"]["type"]      = "bool";
    ui_schema["disable_key_expansion"]["order"]     = 3;

    ui_schema["hide_empty_zones"]["title"]          = QT_TRANSLATE_NOOP("Settings", "Hide Empty Zones");
    ui_schema["hide_empty_zones"]["type"]           = "bool";
    ui_schema["hide_empty_zones"]["description"]    = QT_TRANSLATE_NOOP("Settings", "Hides empty zones from the device view");
    ui_schema["hide_empty_zones"]["order"]          = 5;

    /*-----------------------------------------------------*\
    | Legacy keys kept so existing files still validate     |
    \*-----------------------------------------------------*/
    const char* hidden_keys[] = { "language", "minimize_on_close", "monochrome_tray_icon", "compact_tabs", "tabs_on_top" };

    for(const char* key : hidden_keys)
    {
        ui_schema[key]["type"]      = (std::string(key) == "language") ? "string" : "bool";
        ui_schema[key]["visible"]   = false;
    }

    settings_manager->RegisterSettingsSchemaComplete("UserInterface", QT_TRANSLATE_NOOP("Settings", "Device Pages"), ui_schema, 0, true, false);

#if defined(_WIN32)
    json drivers_schema;

    drivers_schema["shared_smbus_access"]["title"]          = QT_TRANSLATE_NOOP("Settings", "Shared SMBus Access (restart required)");
    drivers_schema["shared_smbus_access"]["type"]           = "bool";
    drivers_schema["shared_smbus_access"]["default"]        = true;

    drivers_schema["smbus_sleep_mode"]["title"]             = QT_TRANSLATE_NOOP("Settings", "SMBus Sleep Mode (restart required)");
    drivers_schema["smbus_sleep_mode"]["type"]              = "integer";
    drivers_schema["smbus_sleep_mode"]["enum"][0]           = 0;
    drivers_schema["smbus_sleep_mode"]["enumNames"][0]      = "Always Busy";
    drivers_schema["smbus_sleep_mode"]["enum"][1]           = 1;
    drivers_schema["smbus_sleep_mode"]["enumNames"][1]      = "Short Busy";
    drivers_schema["smbus_sleep_mode"]["enum"][2]           = 2;
    drivers_schema["smbus_sleep_mode"]["enumNames"][2]      = "Always Sleep";
    drivers_schema["smbus_sleep_mode"]["default"]           = 2;

    settings_manager->RegisterSettingsSchema("Drivers", QT_TRANSLATE_NOOP("Settings", "Drivers"), drivers_schema);
#endif
}

/*---------------------------------------------------------*\
| Interface                                                 |
\*---------------------------------------------------------*/
void TrapShackWindow::BuildInterface()
{
    QElapsedTimer building;
    building.start();

    TrapShackAmbient* central = new TrapShackAmbient(this);
    QHBoxLayout*      layout  = new QHBoxLayout(central);
    ambient = central;

    central->setObjectName("PageHost");
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    /*-----------------------------------------------------*\
    | The classic shell: sidebar, pages, banner, bar        |
    \*-----------------------------------------------------*/
    QWidget*     shell        = new QWidget(central);
    QHBoxLayout* shell_layout = new QHBoxLayout(shell);
    shell_layout->setContentsMargins(0, 0, 0, 0);
    shell_layout->setSpacing(0);
    classic_shell = shell;

    shell_layout->addWidget(BuildSidebar());

    page_stack      = new QStackedWidget(shell);
    page_stack->setObjectName("PageStack");

    lighting_page   = new TrapShackLightingPage(this);
    effects_page    = new TrapShackEffectsPage(this);
    devices_page    = new TrapShackDevicesPage(this);
    fans_page       = new TrapShackFansPage(this);
    profiles_page   = new TrapShackProfilesPage(this);
    /* Settings and Home are part of the new interface; the stack keeps their places */
    QWidget* settings_slot = new QWidget(this);
    QWidget* home_slot     = new QWidget(this);

    page_stack->addWidget(lighting_page);
    page_stack->addWidget(effects_page);
    page_stack->addWidget(devices_page);
    page_stack->addWidget(fans_page);
    connect(fans_page, &TrapShackFansPage::StatusChanged, this, [this]()
    {
        const QString stopped = fans_page->LastStatus().value("pump_stopped").toString();
        if(stopped != stopped_pump)
        {
            stopped_pump = stopped;
            UpdateHealth();
        }
    });
    page_stack->addWidget(profiles_page);
    page_stack->addWidget(settings_slot);
    page_stack->addWidget(home_slot);

    QWidget*     column        = new QWidget(shell);
    QVBoxLayout* column_layout = new QVBoxLayout(column);

    column->setObjectName("PageColumn");
    column_layout->setContentsMargins(0, 0, 0, 0);
    column_layout->setSpacing(0);
    column_layout->addWidget(BuildHealthBanner());
    column_layout->addWidget(page_stack, 1);
    column_layout->addWidget(BuildNowPlaying());

    shell_layout->addWidget(column, 1);
    layout->addWidget(shell, 1);

    setCentralWidget(central);

    /*-----------------------------------------------------*\
    | The new interface on top; if it can't load for any    |
    | reason the classic one simply stays                   |
    \*-----------------------------------------------------*/
    if(BuildModernUi(central))
    {
        shell->hide();
        layout->addWidget(quick, 1);

        /* Classic pages show inside the new shell's content area */
        page_stack->setParent(central);
        page_stack->hide();
    }

    /* How long the window took to build: in the log, and checked by the app test */
    build_ms = building.elapsed();
    LOG_INFO("[TrapShack] Window ready in %lld ms", (long long)build_ms);
}

bool TrapShackWindow::BuildModernUi(QWidget* host)
{
    /*-----------------------------------------------------*\
    | "Draw the app with the graphics card" off: Qt Quick's |
    | CPU renderer. Must be chosen before the first view    |
    \*-----------------------------------------------------*/
    if(TrapShackTheme::Settings()->value("ui/software", false).toBool())
    {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    }

    /* Crisp text: the system's own font rendering (ClearType on Windows) */
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);

    TrapShackQuick::Register();
    TrapShackAccessible::Register();

    games  = new TrapShackGames(this);
    bridge = new TrapShackBridge(this);

    /* Coolers and screens: their page, and previews of what each screen will show */
    screens = new TrapShackScreens(this);
    connect(screens, &TrapShackScreens::failed, bridge, &TrapShackBridge::problem);
    connect(screens, &TrapShackScreens::changed, this, [this]() { UpdateHealth(); });
    connect(screens, &TrapShackScreens::changed, bridge, &TrapShackBridge::CoolersChanged);

    QQuickWidget* view = MakeQuickView(host);
    view->setSource(QUrl(MAIN_QML));

    if(view->status() != QQuickWidget::Ready)
    {
        for(const QQmlError& error : view->errors())
        {
            LOG_ERROR("[TrapShack] New interface failed to load: %s", error.toString().toStdString().c_str());
            modern_errors += error.toString() + " | ";
        }

        delete view;
        delete bridge;
        bridge = nullptr;
        return(false);
    }

    quick = view;

    /* From here the classic pages are dressed when one is opened, not on every colour change */
    TrapShackTheme::Get()->DressClassicPages(QColor());

    rest_timer.setSingleShot(true);
    rest_timer.setInterval(REST_AFTER_MS);
    connect(&rest_timer, &QTimer::timeout, this, &TrapShackWindow::Rest);
    away_timer = new QTimer(this);
    away_timer->setObjectName("awayTimer");
    connect(away_timer, &QTimer::timeout, bridge, &TrapShackBridge::pollFans);
    connect(games, &TrapShackGames::Changed, this, &TrapShackWindow::FollowGame, Qt::QueuedConnection);

    /* Asked for while the pages are away: the one to come back to */
    connect(bridge, &TrapShackBridge::pageRequested, this, [this](const QString& page) { if(pages_put_away) page_before_gaming = page; });

    connect(this, &TrapShackWindow::DetectionStateChanged, bridge, [this](bool running, int, QString) { bridge->SetScanning(running); });

    /* Back from a device's page: the new device list again */
    connect(devices_page, &TrapShackDevicesPage::BackToList, this, [this]()
    {
        ShowClassicPage(QString());
        emit bridge->pageRequested("devices");
    });
    return(true);
}

QQuickWidget* TrapShackWindow::MakeQuickView(QWidget* host)
{
    QQuickWidget* view = new QQuickWidget(host);

    view->setResizeMode(QQuickWidget::SizeRootObjectToView);
    view->setClearColor(TrapShackTheme::Window());
    bridge->SetEngine(view->engine());
    screens->SetEngine(view->engine());
    view->rootContext()->setContextProperty("app", bridge);
    view->rootContext()->setContextProperty("screens", screens);
    view->engine()->addImageProvider("screens", new TrapShackScreenImages(screens));

    /* Interface warnings (bad bindings and the like) go to the log, and the
       CI run lists them so they get fixed */
    connect(view->engine(), &QQmlEngine::warnings, this, [this](const QList<QQmlError>& list)
    {
        for(const QQmlError& error : list)
        {
            QString text = error.toString();
            LOG_WARNING("[TrapShack] Interface: %s", text.toStdString().c_str());
            if(!interface_warnings.contains(text) && interface_warnings.size() < 60)
            {
                interface_warnings.append(text);
            }
        }
    });
    return(view);
}

void TrapShackWindow::ShowClassicPage(const QString& page)
{
    if(quick == nullptr)
    {
        return;
    }

    if(panel != nullptr)
    {
        ClosePanel();
    }

    static const QMap<QString, int> pages =
    {
        { "colour", PAGE_LIGHTING }, { "looks", PAGE_PROFILES }, { "settings", PAGE_SETTINGS },
        { "devices", PAGE_DEVICES }, { "fans-classic", PAGE_FANS }, { "effects-classic", PAGE_EFFECTS }
    };

    if(!pages.contains(page))
    {
        page_stack->hide();
        return;
    }

    TrapShackTheme::Get()->DressClassicPages(bridge->Accent());
    page_stack->setCurrentIndex(pages.value(page));
    nav_buttons[pages.value(page)]->setChecked(true);
    page_stack->show();
    page_stack->raise();
}

void TrapShackWindow::ShowPanel(const QString& title, QWidget* content, std::function<void()> on_close, const QString& return_page, bool own_buttons,
                                std::function<void()> on_leave, const QString& note)
{
    /*-----------------------------------------------------*\
    | Old look: a window, as before                         |
    \*-----------------------------------------------------*/
    if(quick == nullptr)
    {
        QDialog         dialog(this);
        QVBoxLayout*    layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(22, 20, 22, 18);
        layout->setSpacing(14);
        layout->addWidget(TrapShackUi::MakeLabel(title, "PageTitle", &dialog));
        content->setParent(&dialog);
        layout->addWidget(content, 1);
        if(!own_buttons)
        {
            QPushButton* done = new QPushButton("Done", &dialog);
            TrapShackUi::SetVariant(done, "primary");
            connect(done, &QPushButton::clicked, &dialog, &QDialog::accept);
            QHBoxLayout* footer = new QHBoxLayout();
            footer->addStretch(1);
            footer->addWidget(done);
            layout->addLayout(footer);
        }
        if(QDialog* inner = qobject_cast<QDialog*>(content))
        {
            connect(inner, &QDialog::finished, &dialog, &QDialog::accept);
        }
        dialog.setWindowTitle("TrapShack RGB - " + title);
        dialog.resize(960, 680);
        dialog.exec();
        if(on_leave) on_leave();
        delete content;
        if(on_close) on_close();
        return;
    }

    if(panel != nullptr)
    {
        ClosePanel();
    }

    /*-----------------------------------------------------*\
    | New look: in the page area. Back keeps what was done  |
    \*-----------------------------------------------------*/
    panel = new QWidget(page_stack);
    panel->setObjectName("PanelHost");

    connect(TrapShackUi::FillPanel(panel, title, note, content), &QPushButton::clicked, this, [this]() { ClosePanel(); });

    if(QDialog* inner = qobject_cast<QDialog*>(content))
    {
        connect(inner, &QDialog::finished, this, [this]() { QTimer::singleShot(0, this, [this]() { ClosePanel(); }); });
    }

    panel_leaving = on_leave;
    panel_closed  = on_close;
    panel_return = return_page;

    TrapShackTheme::Get()->DressClassicPages(bridge->Accent());

    page_stack->addWidget(panel);
    page_stack->setCurrentWidget(panel);
    page_stack->show();
    page_stack->raise();
    emit bridge->pageRequested("panel");
}

void TrapShackWindow::ClosePanel()
{
    if(panel == nullptr)
    {
        return;
    }

    QWidget*              closing   = panel;
    std::function<void()> on_close  = panel_closed;
    QString               back_to   = panel_return;

    if(panel_leaving)
    {
        panel_leaving();
    }

    panel         = nullptr;
    panel_leaving = nullptr;
    panel_closed  = nullptr;
    panel_return.clear();

    page_stack->removeWidget(closing);
    page_stack->hide();
    delete closing;

    if(on_close)
    {
        on_close();
    }

    if(!back_to.isEmpty() && bridge != nullptr)
    {
        emit bridge->pageRequested(back_to);
    }
}

void TrapShackWindow::SetClassicArea(const QRectF& area)
{
    if(page_stack != nullptr && quick != nullptr)
    {
        page_stack->setGeometry(area.toRect().translated(quick->pos()));
        page_stack->raise();
    }
}

void TrapShackWindow::HealthRun(bool second)
{
    if(second)
    {
        if(health_second_run) health_second_run();
        UpdateHealth();
    }
    else
    {
        if(health_run) health_run();
        QTimer::singleShot(1500, this, [this]() { UpdateHealth(); });
    }
}

bool TrapShackWindow::OpenDeviceAt(int index)
{
    if(quick == nullptr)
    {
        NavigateTo(PAGE_DEVICES);
        return(devices_page->OpenDeviceAt(index));
    }

    /* The device's page is part of the new interface */
    bool opened = devices_page->OpenDeviceAt(index);
    ShowClassicPage(QString());
    emit bridge->pageRequested("devices-detail");
    return(opened);
}

void TrapShackWindow::HealthDismiss()
{
    health_dismissed = health_signature;
    UpdateHealth();
}

/*---------------------------------------------------------*\
| Where a saved look's lighting-page state is kept          |
\*---------------------------------------------------------*/
static QString LookKey(const std::string& profile_name)
{
    return(QString("looks/%1").arg(QString::fromLatin1(QByteArray::fromStdString(profile_name).toHex())));
}

/*---------------------------------------------------------*\
| A profile keeps its look as well, next to the devices'    |
| colors. Screens stay out: their pictures are the app's    |
\*---------------------------------------------------------*/
static const char* const LOOK_IN_PROFILE = "trapshack_look";

static json LookForProfile(QVariantMap look)
{
    look.remove("screens");
    return(json::parse(QJsonDocument(QJsonObject::fromVariantMap(look)).toJson(QJsonDocument::Compact).toStdString()));
}

/* Profiles read and found without one, so each is read once */
static QSet<QString>& WithoutLook()
{
    static QSet<QString> none;
    return(none);
}

QVariantMap TrapShackWindow::SavedLook(const std::string& name)
{
    const QString key  = LookKey(name);
    QVariantMap   look = TrapShackTheme::Settings()->value(key).toMap();
    if(!look.isEmpty() || WithoutLook().contains(key) || IsHiddenProfile(name))
    {
        return(look);
    }

    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();
    if(profile_manager == nullptr) return(look);

    const std::vector<std::string> all = profile_manager->GetProfileList();
    if(std::find(all.begin(), all.end(), name) == all.end()) return(look);

    const json profile = profile_manager->ReadProfileJSON(name);
    if(profile.is_object() && profile.contains(LOOK_IN_PROFILE) && profile[LOOK_IN_PROFILE].is_object())
    {
        look = QJsonDocument::fromJson(QByteArray::fromStdString(profile[LOOK_IN_PROFILE].dump())).object().toVariantMap();
    }

    if(look.isEmpty()) WithoutLook().insert(key);
    else               TrapShackTheme::Settings()->setValue(key, look);
    return(look);
}

static QString BrandMarkup()
{
    return(TrapShackUi::WordmarkMarkup(17));
}

QWidget* TrapShackWindow::BuildSidebar()
{
    QFrame*         sidebar = new QFrame(this);
    QVBoxLayout*    layout  = new QVBoxLayout(sidebar);

    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(236);
    layout->setContentsMargins(0, 22, 0, 18);
    layout->setSpacing(4);

    /*-----------------------------------------------------*\
    | Brand                                                 |
    \*-----------------------------------------------------*/
    QWidget*        brand        = new QWidget(sidebar);
    QHBoxLayout*    brand_layout = new QHBoxLayout(brand);
    QLabel*         logo         = new QLabel(brand);
    QLabel*         wordmark     = new QLabel(brand);

    brand_layout->setContentsMargins(20, 0, 16, 0);
    brand_layout->setSpacing(10);

    logo->setFixedSize(36, 36);
    logo->setPixmap(TrapShackUi::LoadLogo(36, devicePixelRatioF(), false));

    wordmark->setObjectName("Wordmark");
    wordmark->setTextFormat(Qt::RichText);
    wordmark->setText(BrandMarkup());

    brand_layout->addWidget(logo);
    brand_layout->addWidget(wordmark, 1);

    layout->addWidget(brand);
    layout->addSpacing(28);

    /*-----------------------------------------------------*\
    | Navigation                                            |
    \*-----------------------------------------------------*/

    nav_buttons[PAGE_HOME]     = new TrapShackNavButton(TrapShackRGBFont::pc_case,            "Home",        sidebar);
    nav_buttons[PAGE_LIGHTING] = new TrapShackNavButton(TrapShackRGBFont::bulb,               "Color",      sidebar);
    nav_buttons[PAGE_EFFECTS]  = new TrapShackNavButton(TrapShackRGBFont::ledstrip,           "Effects",     sidebar);
    nav_buttons[PAGE_PROFILES] = new TrapShackNavButton(TrapShackRGBFont::virtual_controller, "Looks",       sidebar);
    nav_buttons[PAGE_DEVICES]  = new TrapShackNavButton(TrapShackRGBFont::controller,         "Devices",     sidebar);
    nav_buttons[PAGE_FANS]     = new TrapShackNavButton(TrapShackRGBFont::cooler,             "Fan Control", sidebar);
    nav_buttons[PAGE_SETTINGS] = new TrapShackNavButton(TrapShackRGBFont::options,            "Settings",    sidebar);

    for(int page = 0; page < PAGE_COUNT; page++)
    {
        connect(nav_buttons[page], &QAbstractButton::clicked, this, [this, page]() { NavigateTo(page); });
    }

    /*-----------------------------------------------------*\
    | Sections, like a proper RGB suite                     |
    \*-----------------------------------------------------*/
    auto section = [sidebar, layout](const QString& title)
    {
        QLabel* label = new QLabel(title, sidebar);
        label->setObjectName("NavSection");
        layout->addSpacing(14);
        layout->addWidget(label);
        layout->addSpacing(2);
    };

    layout->addWidget(nav_buttons[PAGE_HOME]);
    section("LIGHTING");
    layout->addWidget(nav_buttons[PAGE_LIGHTING]);
    layout->addWidget(nav_buttons[PAGE_EFFECTS]);
    layout->addWidget(nav_buttons[PAGE_PROFILES]);
    section("HARDWARE");
    layout->addWidget(nav_buttons[PAGE_DEVICES]);
    layout->addWidget(nav_buttons[PAGE_FANS]);

    layout->addStretch(1);
    layout->addWidget(nav_buttons[PAGE_SETTINGS]);

    /*-----------------------------------------------------*\
    | Status: is the background service keeping the look?   |
    | Plain text under a hairline, no indicator lights.     |
    \*-----------------------------------------------------*/
    QWidget*        status_holder   = new QWidget(sidebar);
    QVBoxLayout*    holder_layout   = new QVBoxLayout(status_holder);
    QFrame*         status          = new QFrame(status_holder);
    QVBoxLayout*    status_layout   = new QVBoxLayout(status);

    holder_layout->setContentsMargins(12, 8, 12, 14);
    holder_layout->addWidget(status);

    status->setObjectName("SidebarStatus");
    status_box = status;

    status_layout->setContentsMargins(14, 12, 14, 10);
    status_layout->setSpacing(3);

    status_text = new QLabel(status);
    status_text->setObjectName("StatusTitle");
    status_text->setWordWrap(true);

    status_detail = new QLabel(status);
    status_detail->setObjectName("StatusDetail");
    status_detail->setWordWrap(true);

    status_action = new QPushButton("Turn On", status);
    status_action->setObjectName("StatusAction");
    status_action->setCursor(Qt::PointingHandCursor);
    status_action->setFlat(true);
    connect(status_action, &QPushButton::clicked, this, [this]()
    {
        if(IsServiceMode() && service_outdated)
        {
            UpdateService();
        }
        else
        {
            NavigateTo(PAGE_SETTINGS);
        }
    });

    status_layout->addWidget(status_text);
    status_layout->addWidget(status_detail);
    status_layout->addWidget(status_action, 0, Qt::AlignLeft);

    layout->addWidget(status_holder);

    return(sidebar);
}

void TrapShackWindow::UpdateSidebarStatus()
{
    if(status_box == nullptr)
    {
        return;
    }

    std::size_t device_count = Controllers().size();
    QString     devices      = (device_count == 0) ? QString("No devices yet")
                             : QString("%1 device%2 connected").arg(device_count).arg(device_count == 1 ? QString() : QString("s"));
    bool        needs_action = false;
    QString     title;

    QString     action       = "Turn On";

    if(IsServiceMode() && service_outdated)
    {
        title        = service_busy ? QString("Updating background service…") : QString("Background service needs an update");
        action       = "Update Now";
        needs_action = !service_busy;
    }
    else if(IsServiceMode())
    {
        title = "Lighting restores at startup";
    }
    else if(ServiceSupported() && ServiceInstalled())
    {
        title        = "Startup restore is paused";
        needs_action = true;
    }
    else if(ServiceSupported())
    {
        title        = "Startup restore is off";
        needs_action = true;
    }
    else
    {
        title = "Running in app mode";
    }

    status_text->setText(title);
    status_detail->setText(devices);
    status_action->setText(action);
    status_action->setVisible(needs_action);

    nav_buttons[PAGE_DEVICES]->SetBadge(device_count > 0 ? QString::number(device_count) : QString());
}

/*---------------------------------------------------------*\
| Now playing: the current look on every page, with         |
| brightness and on/off a click away                        |
\*---------------------------------------------------------*/
QWidget* TrapShackWindow::BuildNowPlaying()
{
    QFrame*      bar    = new QFrame(this);
    QHBoxLayout* layout = new QHBoxLayout(bar);

    bar->setObjectName("NowPlaying");
    layout->setContentsMargins(28, 12, 28, 12);
    layout->setSpacing(16);

    now_preview = new TrapShackGlowPreview(bar);
    now_preview->setFixedSize(96, 46);
    now_preview->SetCornerRadius(11.0);

    QVBoxLayout* texts = new QVBoxLayout();
    texts->setSpacing(1);
    now_title  = TrapShackUi::MakeLabel("", "NowTitle", bar);
    now_detail = TrapShackUi::MakeLabel("", "Hint", bar);
    texts->addStretch(1);
    texts->addWidget(now_title);
    texts->addWidget(now_detail);
    texts->addStretch(1);

    QLabel* sun = TrapShackUi::MakeLabel("Brightness", "Hint", bar);

    now_brightness = new QSlider(Qt::Horizontal, bar);
    now_brightness->setRange(0, 100);
    now_brightness->setFixedWidth(220);
    now_brightness->setCursor(Qt::PointingHandCursor);

    now_brightness_text = TrapShackUi::MakeLabel("", "Value", bar);
    now_brightness_text->setMinimumWidth(40);

    now_power = new QPushButton("Turn off", bar);
    now_power->setCursor(Qt::PointingHandCursor);
    TrapShackUi::SetVariant(now_power, "ghost");

    QPushButton* change = new QPushButton("Effects", bar);
    change->setCursor(Qt::PointingHandCursor);

    layout->addWidget(now_preview);
    layout->addLayout(texts, 1);
    layout->addWidget(sun);
    layout->addWidget(now_brightness);
    layout->addWidget(now_brightness_text);
    layout->addSpacing(8);
    layout->addWidget(now_power);
    layout->addWidget(change);

    connect(now_brightness, &QSlider::valueChanged, this, [this](int value)
    {
        now_brightness_text->setText(QString("%1%").arg(value));
        lighting_page->SetBrightness(value);
    });
    connect(now_power, &QPushButton::clicked, this, [this]() { lighting_page->Power(); });
    connect(change,    &QPushButton::clicked, this, [this]() { NavigateTo(PAGE_EFFECTS); });
    connect(lighting_page, &TrapShackLightingPage::LookChanged, this, [this]() { RefreshNowPlaying(); });

    RefreshNowPlaying();
    return(bar);
}

void TrapShackWindow::RefreshNowPlaying()
{
    if(now_preview == nullptr)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | The whole app glows in the colour your PC is showing  |
    \*-----------------------------------------------------*/
    if(ambient != nullptr)
    {
        const TrapShackEffect& effect = TrapShackLighting::Effect(lighting_page->CurrentEffect());
        QColor glow;

        if(!lighting_page->IsOn())
        {
            glow = QColor(90, 90, 110, 120);
        }
        else if(effect.uses_color)
        {
            glow = lighting_page->CurrentColor();
        }
        else if(effect.has_scene_color)
        {
            glow = QColor(RGBGetRValue(effect.scene_color), RGBGetGValue(effect.scene_color), RGBGetBValue(effect.scene_color));
        }
        else
        {
            glow = TrapShackTheme::Get()->Accent();
        }

        /* Near-black or white colours give a soft neutral glow */
        if(glow.value() < 40) glow = QColor(90, 90, 110, 120);

        ambient->SetGlow(glow);
    }

    now_preview->SetState(lighting_page->CurrentEffect(), lighting_page->CurrentColor(),
                          lighting_page->CurrentBrightness(), lighting_page->CurrentSpeed());
    now_title->setText(lighting_page->LookTitle());

    std::size_t count = Controllers().size();
    now_detail->setText(count == 0 ? QString("Looking for devices") : QString("On %1 device%2").arg(count).arg(count == 1 ? "" : "s"));

    now_brightness->blockSignals(true);
    now_brightness->setValue(lighting_page->CurrentBrightness());
    now_brightness->blockSignals(false);
    now_brightness_text->setText(QString("%1%").arg(lighting_page->CurrentBrightness()));
    now_brightness->setEnabled(lighting_page->IsOn());

    now_power->setText(lighting_page->IsOn() ? QString("Turn Off") : QString("Turn On"));
}

void TrapShackWindow::NavigateTo(int page)
{
    if((page < 0) || (page >= PAGE_COUNT))
    {
        return;
    }

    page_stack->setCurrentIndex(page);
    nav_buttons[page]->setChecked(true);

    /*-----------------------------------------------------*\
    | New interface: its own pages, or a classic one in its  |
    | content area                                          |
    \*-----------------------------------------------------*/
    if(quick != nullptr)
    {
        static const char* names[PAGE_COUNT] = { "colour", "effects", "devices", "fans", "looks", "settings", "home" };
        QString name = names[page];

        bool classic_page = false;   /* every page is part of the new interface */

        emit bridge->pageRequested(name);
        ShowClassicPage(classic_page ? name : QString());
    }

    UpdateHealth();
}

void TrapShackWindow::Chrome(QWidget* window)
{
#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Dark native title bar (Windows 10 20H1+) and, on      |
    | Windows 11, a caption that matches the sidebar        |
    \*-----------------------------------------------------*/
    HWND        hwnd        = (HWND)window->winId();
    BOOL        dark        = TRUE;
    COLORREF    caption     = RGB(0x10, 0x12, 0x16);
    COLORREF    border      = RGB(0x2B, 0x2D, 0x34);
    COLORREF    text_color  = RGB(0xF3, 0xF3, 0xF6);

    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark,       sizeof(dark));
    DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */,           &caption,    sizeof(caption));
    DwmSetWindowAttribute(hwnd, 34 /* DWMWA_BORDER_COLOR */,            &border,     sizeof(border));
    DwmSetWindowAttribute(hwnd, 36 /* DWMWA_TEXT_COLOR */,              &text_color, sizeof(text_color));
#else
    (void)window;
#endif
}

void TrapShackWindow::ApplyTintedIcons()
{
    QColor accent = TrapShackTheme::Get()->Accent();
    QIcon  icon;
    icon.addPixmap(QPixmap::fromImage(TrapShackTheme::TintedLogo(":/images/logo_small.png", accent)));
    icon.addPixmap(QPixmap::fromImage(TrapShackTheme::TintedLogo(":/images/logo.png", accent)));
    setWindowIcon(icon);

    if(tray_icon != nullptr)
    {
        tray_icon->setIcon(QIcon(QPixmap::fromImage(TrapShackTheme::TintedLogo(":/images/logo_small.png", accent))));
    }
}

void TrapShackWindow::onAccentChanged()
{
    ApplyTintedIcons();

    QLabel* wordmark = findChild<QLabel*>("Wordmark");

    if(wordmark != nullptr)
    {
        wordmark->setText(BrandMarkup());
    }

    const QWidgetList widgets = QApplication::allWidgets();

    for(QWidget* widget : widgets)
    {
        widget->update();
    }
}

/*---------------------------------------------------------*\
| Tray                                                      |
\*---------------------------------------------------------*/
/*---------------------------------------------------------*\
| Explicit QAction + connect works the same on every Qt     |
| version (the functor addAction overloads moved in Qt 6)   |
\*---------------------------------------------------------*/
static QAction* AddMenuAction(QMenu* menu, const QIcon& icon, const QString& text, QObject* context, std::function<void()> handler)
{
    QAction* action = menu->addAction(icon, text);

    QObject::connect(action, &QAction::triggered, context, [handler]() { handler(); });

    return(action);
}

static QIcon SwatchIcon(const QColor& color)
{
    QPixmap pixmap(28, 28);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(255, 255, 255, 60), 1.5));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(4.0, 4.0, 20.0, 20.0));

    return(QIcon(pixmap));
}

void TrapShackWindow::BuildTray()
{
    tray_icon = new QSystemTrayIcon(this);
    tray_icon->setIcon(QIcon(":/images/logo_small.png"));
    tray_icon->setToolTip("TrapShack RGB");
    ApplyTintedIcons();

    tray_menu           = new QMenu(this);
    tray_profiles_menu  = new QMenu("Profiles", tray_menu);
    tray_cooling_menu   = new QMenu("Cooling", tray_menu);

    static const struct { const char* key; const char* name; } presets[] = { { "quiet", "Silent" }, { "balanced", "Balanced" }, { "performance", "Performance" }, { "full", "Full Speed" }, { "custom", "Custom" } };

    for(const auto& preset : presets)
    {
        const QString key = preset.key;
        QAction* action = AddMenuAction(tray_cooling_menu, QIcon(), preset.name, this, [this, key]() { fans_page->SetPresetFromApp(key); });
        action->setData(key);
        action->setCheckable(true);
    }

    /* What is on now is ticked: asked for as the menu opens, and again once the fans have answered */
    connect(tray_menu, &QMenu::aboutToShow, this, [this]() { UpdateTrayState(); fans_page->PollOnce(); });
    connect(fans_page, &TrapShackFansPage::StatusChanged, this, &TrapShackWindow::UpdateTrayState);
    connect(lighting_page, &TrapShackLightingPage::LookChanged, this, &TrapShackWindow::UpdateTrayState);

    connect(tray_icon, &QSystemTrayIcon::activated, this, &TrapShackWindow::onTrayActivated);

    UpdateTrayMenu();

    tray_icon->setContextMenu(tray_menu);

    UpdateTrayVisibility();
}

void TrapShackWindow::UpdateTrayMenu()
{
    if(tray_menu == nullptr)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Drop the old quick colour submenu before rebuilding   |
    \*-----------------------------------------------------*/
    const QList<QMenu*> submenus = tray_menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly);

    for(QMenu* submenu : submenus)
    {
        if((submenu != tray_profiles_menu) && (submenu != tray_cooling_menu))
        {
            submenu->deleteLater();
        }
    }

    tray_menu->clear();
    tray_profiles_menu->clear();

    tray_readings = tray_menu->addAction(QString());
    tray_readings->setEnabled(false);
    AddMenuAction(tray_menu, QIcon(), "Open TrapShack RGB", this, [this]() { ShowFromTray(); });
    AddMenuAction(tray_menu, QIcon(), "Gaming View", this, [this]() { OpenGamingView(); });
    tray_menu->addSeparator();

    /*-----------------------------------------------------*\
    | Profiles                                              |
    \*-----------------------------------------------------*/
    std::vector<std::string> profiles = UserProfiles();

    for(const std::string& profile : profiles)
    {
        QAction* action = AddMenuAction(tray_profiles_menu, QIcon(), QString::fromStdString(profile).replace("&", "&&"), this, [this, profile]() { ApplyProfile(profile); });
        action->setData(QString::fromStdString(profile));
        action->setCheckable(true);
    }

    if(profiles.empty())
    {
        QAction* none = tray_profiles_menu->addAction("No saved profiles yet");
        none->setEnabled(false);
    }

    tray_menu->addMenu(tray_profiles_menu);
    tray_menu->addMenu(tray_cooling_menu);

    /*-----------------------------------------------------*\
    | Quick colours                                         |
    \*-----------------------------------------------------*/
    QMenu* colors_menu = tray_menu->addMenu("Quick Colors");

    struct QuickColor { const char* name; QColor color; };

    const QuickColor quick_colors[] =
    {
        { "Red",            QColor(0xFF, 0x00, 0x00) },
        { "Orange",         QColor(0xFF, 0x40, 0x00) },
        { "Yellow",         QColor(0xFF, 0xC0, 0x00) },
        { "Green",          QColor(0x00, 0xFF, 0x00) },
        { "Cyan",           QColor(0x00, 0xFF, 0xFF) },
        { "Blue",           QColor(0x00, 0x00, 0xFF) },
        { "Purple",         QColor(0x80, 0x00, 0xFF) },
        { "Pink",           QColor(0xFF, 0x00, 0x60) },
        { "White",          QColor(0xFF, 0xFF, 0xFF) },
    };

    for(const QuickColor& quick : quick_colors)
    {
        QColor color = quick.color;
        AddMenuAction(colors_menu, SwatchIcon(color), quick.name, this, [this, color]() { lighting_page->ApplyQuickColor(color); });
    }

    AddMenuAction(tray_menu, QIcon(), "Rainbow", this, [this]() { lighting_page->ApplyEffectId(EFFECT_RAINBOW); });

    tray_brightness_menu = tray_menu->addMenu("Brightness");

    for(int level : { 100, 75, 50, 25 })
    {
        QAction* action = AddMenuAction(tray_brightness_menu, QIcon(), QString("%1 %").arg(level), this, [this, level]() { lighting_page->SetBrightness(level); });
        action->setData(level);
        action->setCheckable(true);
    }

    tray_lights = AddMenuAction(tray_menu, QIcon(), "Lights On", this, [this]() { lighting_page->Power(); });
    tray_lights->setCheckable(true);

    tray_menu->addSeparator();
    AddMenuAction(tray_menu, QIcon(), "Exit", this, [this]() { ExitApplication(); });

    UpdateTrayState();
}

/*---------------------------------------------------------*\
| The temperatures, and a tick at the profile, the preset   |
| and the brightness that are on. A preset can be picked    |
| only while TrapShack runs the fans                        |
\*---------------------------------------------------------*/
void TrapShackWindow::UpdateTrayState()
{
    const QString profile = QString::fromStdString(ActiveProfile());

    for(QAction* action : tray_profiles_menu->actions())
    {
        action->setChecked(!profile.isEmpty() && (action->data().toString() == profile));
    }

    const QJsonObject status = fans_page->LastStatus();
    const bool        runs   = fans_page->UnavailableTitle().isEmpty() && status.value("enabled").toBool() && !status.value("fans").toArray().isEmpty();

    tray_cooling_menu->setEnabled(runs);

    for(QAction* action : tray_cooling_menu->actions())
    {
        action->setChecked(runs && (action->data().toString() == status.value("preset").toString()));
    }

    tray_lights->setChecked(lighting_page->IsOn());
    tray_brightness_menu->setEnabled(lighting_page->IsOn());

    for(QAction* action : tray_brightness_menu->actions())
    {
        action->setChecked(action->data().toInt() == lighting_page->CurrentBrightness());
    }

    /* Nothing is said of what nobody reads */
    const bool  fahrenheit = TrapShackTheme::Settings()->value("ui/fahrenheit", false).toBool();
    QStringList readings;

    for(const auto& part : { std::pair<const char*, const char*> { "cpu", "CPU" }, { "gpu", "GPU" }, { "liquid", "Liquid" } })
    {
        const double celsius = fans_page->UnavailableTitle().isEmpty() ? status.value(part.first).toDouble(-1.0) : -1.0;

        if(celsius > 0.0)
        {
            readings << QString("%1 %2 %3").arg(part.second).arg(qRound(fahrenheit ? celsius * 1.8 + 32.0 : celsius)).arg(fahrenheit ? "°F" : "°C");
        }
    }

    tray_readings->setText(readings.join("   "));
    tray_readings->setVisible(!readings.isEmpty());
    tray_icon->setToolTip(readings.isEmpty() ? QString("TrapShack RGB") : "TrapShack RGB\n" + readings.join("   "));
}

void TrapShackWindow::UpdateTrayVisibility()
{
    if(tray_icon == nullptr)
    {
        return;
    }

    if(ShowsTrayIcon() || started_minimized)
    {
        tray_icon->show();
    }
    else
    {
        tray_icon->hide();
    }
}

void TrapShackWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if((reason == QSystemTrayIcon::Trigger) || (reason == QSystemTrayIcon::DoubleClick))
    {
        if(gaming_view == nullptr && isVisible() && !isMinimized())
        {
            hide();
            TrimMemory();
        }
        else
        {
            ShowFromTray();
        }
    }
}

void TrapShackWindow::ShowFromTray()
{
    LeaveGamingView();
    show();

    if(isMinimized())
    {
        showNormal();
    }

    raise();
    activateWindow();
}

void TrapShackWindow::OpenGamingView(bool quietly)
{
    if(quick == nullptr || gaming_view != nullptr)
    {
        return;
    }

    if(panel != nullptr)
    {
        ClosePanel();
    }

    gaming_view = new TrapShackGamingView();
    connect(gaming_view, &TrapShackGamingView::Back, this, &TrapShackWindow::ShowFromTray, Qt::QueuedConnection);
    connect(gaming_view, &TrapShackGamingView::Read, bridge, &TrapShackBridge::pollFans);        /* for the icon by the clock */
    gaming_view->setAttribute(Qt::WA_ShowWithoutActivating, quietly);
    gaming_view->show();
    hide();

    /* The button that was pressed is on one of the pages */
    QTimer::singleShot(0, this, [this]() { PutPagesAway(); });
}

void TrapShackWindow::PutPagesAway()
{
    QQuickItem* root   = quick->rootObject();
    QVariant    editing = false;

    if((gaming_view == nullptr && isVisible()) || root == nullptr)
    {
        return;
    }

    QMetaObject::invokeMethod(root, "beforeRest", Q_RETURN_ARG(QVariant, editing));
    page_before_gaming = root->property("page").toString();

    /* A change that waits for Apply would be lost */
    if(!editing.toBool())
    {
        pages_put_away = true;

        /* The view goes with its pages: it holds as much memory again */
        QQuickWidget* before = quick;
        quick = MakeQuickView(before->parentWidget());
        delete before->parentWidget()->layout()->replaceWidget(before, quick);
        quick->show();      /* once the window is */
        away_timer->start(AWAY_POLL_MS);
        delete before;
    }
    TrimMemory();
    QTimer::singleShot(3000, this, [this]() { if(!isVisible()) TrimMemory(); });     /* what the graphics card gives back late */
}

void TrapShackWindow::LeaveGamingView()
{
    if(gaming_view == nullptr)
    {
        return;
    }

    BringPagesBack();
    gaming_view->hide();
    gaming_view->deleteLater();
    gaming_view     = nullptr;
    opened_for_game = false;
}

void TrapShackWindow::Rest()
{
    if(gaming_view == nullptr && panel == nullptr && !isVisible())
    {
        PutPagesAway();
    }
}

void TrapShackWindow::BringPagesBack()
{
    if(pages_put_away)
    {
        pages_put_away = false;
        away_timer->stop();
        quick->setSource(QUrl(MAIN_QML));
        emit bridge->pageRequested(page_before_gaming);
    }
}

/* A game with a profile started, or the last one closed */
void TrapShackWindow::FollowGame()
{
    const QString now = games->On();

    if(now == game_before)
    {
        return;
    }

    const bool started = game_before.isEmpty();
    game_before        = now;

    if(started && gaming_view == nullptr && isVisible() && TrapShackTheme::Settings()->value("ui/gaming_with_games", false).toBool())
    {
        OpenGamingView(true);
        opened_for_game = gaming_view != nullptr;
    }
    else if(now.isEmpty() && opened_for_game)
    {
        LeaveGamingView();
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        show();
        setAttribute(Qt::WA_ShowWithoutActivating, false);
    }
}

void TrapShackWindow::showEvent(QShowEvent* event)
{
    rest_timer.stop();
    BringPagesBack();
    QMainWindow::showEvent(event);
}

/* Closed to the clock's corner: kept ready for a while, then its memory goes back */
void TrapShackWindow::hideEvent(QHideEvent* event)
{
    if(quick != nullptr && !event->spontaneous() && !exiting) rest_timer.start();
    QMainWindow::hideEvent(event);
}

void TrapShackWindow::StartMinimized()
{
    started_minimized = true;
    UpdateTrayVisibility();

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Windows only delivers power (sleep/resume) messages   |
    | to windows that have been shown once                  |
    \*-----------------------------------------------------*/
    showMinimized();
#endif

    hide();

    QTimer::singleShot(4000, this, [this]() { TrimMemory(); });
}

void TrapShackWindow::TrimMemory()
{
#ifdef _WIN32
    /*-----------------------------------------------------*\
    | Hand unused memory back to Windows while hidden       |
    \*-----------------------------------------------------*/
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
#endif
}

/*---------------------------------------------------------*\
| Custom title bar                                          |
\*---------------------------------------------------------*/
#ifdef _WIN32
static int FrameThickness(HWND hwnd)
{
    UINT dpi = GetDpiForWindow(hwnd);
    return(GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi));
}

static int CaptionTop(HWND hwnd)
{
    UINT dpi    = GetDpiForWindow(hwnd);
    RECT bounds = { 0, 0, 0, 0 };

    AdjustWindowRectExForDpi(&bounds, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE), dpi);
    return(-bounds.top);
}
#endif

void TrapShackWindow::SetupCustomFrame()
{
#ifdef _WIN32
    if(quick == nullptr || TrapShackTheme::Settings()->value("ui/system_titlebar", false).toBool())
    {
        return;
    }

    winId();

    QWindow* handle = windowHandle();
    auto*    native = (handle != nullptr) ? handle->nativeInterface<QNativeInterface::Private::QWindowsWindow>() : nullptr;

    if(native == nullptr)
    {
        return;     /* not the Windows platform (e.g. the offscreen test run) */
    }

    custom_frame = true;
    UpdateFrameMargins();

    HWND    hwnd   = (HWND)winId();
    MARGINS shadow = { 0, 0, 1, 0 };
    int     corner = 2;     /* DWMWCP_ROUND: Windows 11 rounded corners */

    DwmExtendFrameIntoClientArea(hwnd, &shadow);
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));

    /*-----------------------------------------------------*    | The interface is already loaded and read "no custom   |
    | frame": tell it, or the title bar would have no       |
    | minimise, maximise or close buttons at all            |
    \*-----------------------------------------------------*/
    emit FrameStateChanged();
#endif
}

void TrapShackWindow::UpdateFrameMargins()
{
#ifdef _WIN32
    if(!custom_frame || windowHandle() == nullptr)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Tell Qt the caption is gone so window sizes it saves  |
    | and restores stay exact                               |
    \*-----------------------------------------------------*/
    auto* native = windowHandle()->nativeInterface<QNativeInterface::Private::QWindowsWindow>();

    if(native != nullptr)
    {
        native->setCustomMargins(QMargins(0, -CaptionTop((HWND)winId()), 0, 0));
    }
#endif
}

void TrapShackWindow::SetTitleBarLayout(qreal height, const QVector<QRectF>& holes, const QRectF& max_rect)
{
    title_height = height;
    title_holes  = holes;
    max_button   = max_rect;
}

void TrapShackWindow::SetMaxHover(bool hover)
{
    if(max_hover != hover)
    {
        max_hover = hover;
        emit FrameStateChanged();
    }
}

void TrapShackWindow::ToggleMaximized()
{
    if(isMaximized())
    {
        showNormal();
    }
    else
    {
        showMaximized();
    }
}

void TrapShackWindow::RunFrameTest()
{
    /*-----------------------------------------------------*\
    | CI: check the custom title bar on a real Windows      |
    | desktop, then quit                                    |
    \*-----------------------------------------------------*/
    QString folder = qEnvironmentVariable("TRAPSHACK_FRAME_TEST");
    QStringList lines;

    lines << QString("custom frame: %1").arg(custom_frame ? "yes" : "no");

#ifdef _WIN32
    HWND hwnd = (HWND)winId();
    RECT window_rect, client_rect;
    POINT origin = { 0, 0 };

    GetWindowRect(hwnd, &window_rect);
    GetClientRect(hwnd, &client_rect);
    ClientToScreen(hwnd, &origin);

    int top_gap = origin.y - window_rect.top;
    lines << QString("client top gap: %1 px").arg(top_gap);
    lines << QString("%1 caption removed").arg(top_gap == 0 ? "PASS" : "FAIL");
#endif

    QRect before = geometry();
    QByteArray saved = saveGeometry();
    restoreGeometry(saved);
    QApplication::processEvents();
    QRect after = geometry();

    lines << QString("geometry before %1x%2 after %3x%4").arg(before.width()).arg(before.height()).arg(after.width()).arg(after.height());
    lines << QString("%1 size kept on restore").arg(before.size() == after.size() ? "PASS" : "FAIL");

    QScreen* screen = this->screen();
    if(screen != nullptr)
    {
        QRect area = frameGeometry().adjusted(-24, -24, 24, 24);
        screen->grabWindow(0, area.x(), area.y(), area.width(), area.height()).save(QDir(folder).filePath("frame.png"));
    }

    QFile report(QDir(folder).filePath("frame-report.txt"));
    if(report.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        report.write(lines.join("\n").toUtf8());
    }

    QTimer::singleShot(200, qApp, []() { QCoreApplication::exit(0); });
}

bool TrapShackWindow::nativeEvent(const QByteArray& event_type, void* message, TrapShackNativeResult* result)
{
#ifdef _WIN32
    if(event_type == "windows_generic_MSG")
    {
        MSG* msg = (MSG*)message;

        if(custom_frame)
        {
            HWND hwnd = msg->hwnd;

            switch(msg->message)
            {
                case WM_NCCALCSIZE:
                    if(msg->wParam == TRUE)
                    {
                        /*---------------------------------*\
                        | Keep the side and bottom borders  |
                        | (resize, shadow); drop the caption|
                        \*---------------------------------*/
                        NCCALCSIZE_PARAMS* params = (NCCALCSIZE_PARAMS*)msg->lParam;
                        LONG               top    = params->rgrc[0].top;

                        DefWindowProcW(hwnd, WM_NCCALCSIZE, msg->wParam, msg->lParam);
                        params->rgrc[0].top = top + (IsZoomed(hwnd) ? FrameThickness(hwnd) : 0);

                        if(result != nullptr) *result = 0;
                        return(true);
                    }
                    break;

                case WM_NCHITTEST:
                {
                    LRESULT hit = DefWindowProcW(hwnd, WM_NCHITTEST, msg->wParam, msg->lParam);

                    if(hit == HTCLIENT)
                    {
                        POINT point = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
                        RECT  client;

                        ScreenToClient(hwnd, &point);
                        GetClientRect(hwnd, &client);

                        int     frame = FrameThickness(hwnd);
                        qreal   ratio = devicePixelRatioF();
                        QPointF local(point.x / ratio, point.y / ratio);

                        if(!IsZoomed(hwnd) && point.y < frame)
                        {
                            hit = (point.x < frame * 2) ? HTTOPLEFT : (point.x > client.right - frame * 2) ? HTTOPRIGHT : HTTOP;
                        }
                        else if(max_button.contains(local))
                        {
                            hit = HTMAXBUTTON;          /* Windows 11 snap layouts */
                        }
                        else if(local.y() < title_height)
                        {
                            hit = HTCAPTION;

                            for(const QRectF& hole : title_holes)
                            {
                                if(hole.contains(local))
                                {
                                    hit = HTCLIENT;
                                    break;
                                }
                            }
                        }
                    }

                    if(result != nullptr) *result = hit;
                    return(true);
                }

                case WM_NCMOUSEMOVE:
                    if(msg->wParam == HTMAXBUTTON)
                    {
                        if(!max_hover)
                        {
                            TRACKMOUSEEVENT track = { sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, hwnd, 0 };
                            TrackMouseEvent(&track);
                        }
                        SetMaxHover(true);
                        if(result != nullptr) *result = 0;
                        return(true);
                    }
                    SetMaxHover(false);
                    break;

                case WM_NCMOUSELEAVE:
                case WM_MOUSEMOVE:
                    SetMaxHover(false);
                    if(msg->message == WM_NCMOUSELEAVE) max_pressed = false;
                    break;

                case WM_NCLBUTTONDOWN:
                case WM_NCLBUTTONDBLCLK:
                    if(msg->wParam == HTMAXBUTTON)
                    {
                        max_pressed = true;
                        if(result != nullptr) *result = 0;
                        return(true);
                    }
                    break;

                case WM_NCLBUTTONUP:
                    if(msg->wParam == HTMAXBUTTON)
                    {
                        if(max_pressed)
                        {
                            max_pressed = false;
                            QTimer::singleShot(0, this, [this]() { ToggleMaximized(); });
                        }
                        if(result != nullptr) *result = 0;
                        return(true);
                    }
                    break;

                case WM_DPICHANGED:
                    QTimer::singleShot(0, this, [this]() { UpdateFrameMargins(); });
                    break;

                default:
                    break;
            }
        }

        if(msg->message == ActivateMessage())
        {
            ShowFromTray();

            if(result != nullptr)
            {
                *result = 0;
            }

            return(true);
        }
    }
#endif

    return(QMainWindow::nativeEvent(event_type, message, result));
}

/*---------------------------------------------------------*\
| Closing                                                   |
\*---------------------------------------------------------*/
void TrapShackWindow::ExitApplication()
{
    exiting = true;
    close();
}

void TrapShackWindow::closeEvent(QCloseEvent* event)
{
    if(!exiting && KeepInTray() && event->spontaneous())
    {
        hide();
        event->ignore();
        TrimMemory();
        return;
    }

    exiting = true;
    delete gaming_view;
    gaming_view = nullptr;
    lighting_page->StopFinding();

    if(lighting_dirty || boot_save_timer.isActive())
    {
        boot_save_timer.stop();
        SaveBootLightingNow();
    }

    TrapShackTheme::Settings()->setValue("window/geometry", saveGeometry());
    TrapShackTheme::Settings()->sync();

    /*-----------------------------------------------------*\
    | Never tear down halfway through talking to hardware   |
    \*-----------------------------------------------------*/
    ResourceManager::get()->WaitForDetection();
    ResourceManager::get()->UnregisterResourceManagerCallback(TrapShackResourceManagerCallback, this);

    if(tray_icon != nullptr)
    {
        tray_icon->hide();
    }

    event->accept();
    QApplication::quit();
}

void TrapShackWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);

    if(event->type() == QEvent::WindowStateChange)
    {
        emit FrameStateChanged();
    }

    if((event->type() == QEvent::WindowStateChange) && isMinimized())
    {
        QTimer::singleShot(1500, this, [this]()
        {
            if(isMinimized() || !isVisible())
            {
                TrimMemory();
            }
        });
    }
}

/*---------------------------------------------------------*\
| Sleep / resume when no background service is installed  |
\*---------------------------------------------------------*/
void TrapShackWindow::OnSuspend()
{
    if(!IsServiceMode())
    {
        ResourceManager::get()->GetProfileManager()->LoadAutoProfileSuspend();
    }
}

void TrapShackWindow::OnResume()
{
    if(IsServiceMode())
    {
        return;
    }

    QTimer::singleShot(3000, this, []()
    {
        ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

        if(!profile_manager->LoadAutoProfileResume())
        {
            profile_manager->LoadAutoProfileOpen();
        }
    });
}

/*---------------------------------------------------------*\
| Engine events                                             |
\*---------------------------------------------------------*/
void TrapShackWindow::onDeviceListUpdated()
{
    emit DevicesChanged();
    UpdateSidebarStatus();
}

void TrapShackWindow::onDetectionStarted()
{
    detecting = true;
    emit DetectionStateChanged(true, (int)ResourceManager::get()->GetDetectionPercent(), QString::fromStdString(ResourceManager::get()->GetDetectionString()));
}

void TrapShackWindow::onDetectionProgressUpdated()
{
    unsigned int percent = ResourceManager::get()->GetDetectionPercent();

    detecting = (percent < 100);

    emit DetectionStateChanged(detecting, (int)percent, QString::fromStdString(ResourceManager::get()->GetDetectionString()));
}

void TrapShackWindow::onDetectionEnded()
{
    detecting = false;

    emit DetectionStateChanged(false, 100, QString());
    emit DevicesChanged();

    UpdateSidebarStatus();

    /*-----------------------------------------------------*\
    | No LED-count questions: the background service sizes  |
    | empty addressable headers by itself                   |
    \*-----------------------------------------------------*/

    /*-----------------------------------------------------*\
    | Without the service, the app restores the boot look   |
    | itself the first time it finds the devices            |
    \*-----------------------------------------------------*/
    if(first_detection)
    {
        /*-------------------------------------------------*\
        | No rescan here: a scan restarts every device, which |
        | flashes the lights. The service keeps its devices  |
        | fresh itself (hotplug, after sleep) and restores    |
        | the look after any scan.                            |
        \*-------------------------------------------------*/
        FinishFirstDetection();
    }
}

void TrapShackWindow::FinishFirstDetection()
{
    if(!first_detection)
    {
        return;
    }

    first_detection = false;

    CheckServiceBuild();
    MakeLean();

    /*-------------------------------------------------*\
    | Health checks every 30 s from here on (cheap: a   |
    | registry read and one tiny request)               |
    \*-------------------------------------------------*/
    RememberDevices();
    health_timer.start();

    /*-------------------------------------------------*\
    | Updates: a quiet look shortly after start-up      |
    \*-------------------------------------------------*/
    QTimer::singleShot(4000, this, [this]()
    {
        /* Every time the app opens, so a new version is offered straight away */
        TrapShackTheme::Settings()->remove("updates/last_check");
        CheckForUpdates(false);
        PutLooksInProfiles();
    });

    /*-------------------------------------------------*\
    | First run: a short setup guide                    |
    \*-------------------------------------------------*/
    if(!TrapShackTheme::Settings()->value("setup/done", false).toBool() && !TrapShackSmokeTest::Enabled() && !service_outdated)
    {
        QTimer::singleShot(500, this, &TrapShackWindow::ShowSetup);
    }

    if(!IsServiceMode())
    {
        ResourceManager::get()->GetProfileManager()->LoadAutoProfileOpen();
    }
}

void TrapShackWindow::onProfileListUpdated()
{
    emit ProfilesChanged();
    UpdateTrayMenu();
}

void TrapShackWindow::onShowDialogMessage(QString message)
{
    /*-----------------------------------------------------*\
    | Automated runs must never stop on a message box       |
    \*-----------------------------------------------------*/
    if(TrapShackSmokeTest::Enabled())
    {
        LOG_INFO("[Smoke test] Dialog suppressed: %s", message.toStdString().c_str());
        return;
    }

    std::size_t         hash                = std::hash<std::string>{}(message.toStdString());
    SettingsManager*    settings_manager    = ResourceManager::get()->GetSettingsManager();
    json                log_settings        = settings_manager->GetSettings("LogManager");

    if(log_settings.contains("dialog_no_show_hashes"))
    {
        for(unsigned int list_idx = 0; list_idx < log_settings["dialog_no_show_hashes"].size(); list_idx++)
        {
            if(log_settings["dialog_no_show_hashes"][list_idx] == hash)
            {
                return;
            }
        }
    }

    QMessageBox box(this);
    box.setWindowTitle("TrapShack RGB");
    box.setTextFormat(Qt::RichText);
    box.setText(message);
    box.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextBrowserInteraction);

    QCheckBox* dont_show = new QCheckBox("Don't show this again", &box);
    box.setCheckBox(dont_show);

    box.exec();

    if(dont_show->isChecked())
    {
        log_settings["dialog_no_show_hashes"].push_back(hash);
        settings_manager->SetSettings("LogManager", log_settings);
        settings_manager->SaveSettings();
    }
}

/*---------------------------------------------------------*\
| Shared state                                              |
\*---------------------------------------------------------*/
std::vector<RGBController*> TrapShackWindow::Controllers()
{
    std::vector<RGBController*> visible;
    std::vector<RGBController*> all = ResourceManager::get()->GetRGBControllers();

    for(RGBController* controller : all)
    {
        if((controller != nullptr) && !controller->GetHidden())
        {
            visible.push_back(controller);
        }
    }

    return(visible);
}

bool TrapShackWindow::IsServiceMode()
{
    return(ResourceManager::get()->IsLocalClient());
}

bool TrapShackWindow::IsDetecting()
{
    return(detecting);
}

/*---------------------------------------------------------*\
| Boot lighting                                             |
|                                                           |
|   Whatever you apply last is saved to a hidden profile    |
|   and set as the startup + resume profile, so the PC      |
|   comes back to it without the app being open.            |
\*---------------------------------------------------------*/
void TrapShackWindow::ScheduleBootSave()
{
    lighting_dirty = true;
    boot_save_timer.start();
}

void TrapShackWindow::MarkLightingDirty()
{
    lighting_dirty = true;
}

void TrapShackWindow::onBootSaveTimer()
{
    /* Saving would end the blinking of a device that is looked for: it waits */
    if(lighting_page->Finding() != nullptr)
    {
        boot_save_timer.start();
        return;
    }

    SaveBootLightingNow();
}

void TrapShackWindow::SaveBootLightingNow()
{
    if(ResourceManager::get()->GetRGBControllers().empty() || ResourceManager::get()->GetProfileManager() == nullptr)
    {
        return;
    }

    SaveHidden(BootProfileName());
    SetStartupProfile(BootProfileName());

    lighting_dirty = false;

    emit BootLightingSaved();
}

void TrapShackWindow::SaveHidden(const std::string& name)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager == nullptr)
    {
        return;
    }

    lighting_page->StopFinding();

    /*-----------------------------------------------------*\
    | A saved profile without devices would never pick up   |
    | devices again, so start that one fresh                |
    \*-----------------------------------------------------*/
    json existing = profile_manager->ReadProfileJSON(name);

    if(!existing.empty() && (!existing.contains("controllers") || existing["controllers"].empty()))
    {
        profile_manager->DeleteProfile(name);
    }

    profile_manager->SaveProfile(name);
}

void TrapShackWindow::SetStartupProfile(const std::string& name)
{
    SettingsManager*    settings_manager    = ResourceManager::get()->GetSettingsManager();
    json                settings            = settings_manager->GetSettings("ProfileManager");
    bool                changed             = false;

    auto set_entry = [&](const char* key, bool enabled)
    {
        std::string current_name    = "";
        bool        current_enabled = false;

        if(settings.contains(key))
        {
            current_name    = JsonUtils::JsonGetString(settings[key], "name");
            current_enabled = JsonUtils::JsonGetBool(settings[key], "enabled");
        }

        if((current_name != name) || (current_enabled != enabled))
        {
            settings[key]["name"]       = name;
            settings[key]["enabled"]    = enabled;
            changed                     = true;
        }
    };

    set_entry("service_startup_profile", true);
    set_entry("resume_profile",          true);
    set_entry("open_profile",            !IsServiceMode());

    if(changed)
    {
        settings_manager->SetSettings("ProfileManager", settings);
        settings_manager->SaveSettings();
    }
}

std::string TrapShackWindow::StartupProfile()
{
    json settings = ResourceManager::get()->GetSettingsManager()->GetSettings("ProfileManager");

    if(settings.contains("service_startup_profile") && JsonUtils::JsonGetBool(settings["service_startup_profile"], "enabled"))
    {
        return(JsonUtils::JsonGetString(settings["service_startup_profile"], "name"));
    }

    return("");
}

/*---------------------------------------------------------*\
| Profiles                                                  |
\*---------------------------------------------------------*/
std::vector<std::string> TrapShackWindow::UserProfiles()
{
    std::vector<std::string>    profiles;
    ProfileManager*             profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager == nullptr)
    {
        return(profiles);
    }

    std::vector<std::string> all = profile_manager->GetProfileList();

    for(const std::string& profile : all)
    {
        if(!IsHiddenProfile(profile))
        {
            profiles.push_back(profile);
        }
    }

    std::sort(profiles.begin(), profiles.end(), [](const std::string& a, const std::string& b)
    {
        return(QString::fromStdString(a).compare(QString::fromStdString(b), Qt::CaseInsensitive) < 0);
    });

    return(profiles);
}

std::string TrapShackWindow::ActiveProfile()
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    return((profile_manager != nullptr) ? profile_manager->GetActiveProfile() : std::string());
}

QString TrapShackWindow::ApplyProfile(const std::string& name)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if((profile_manager == nullptr) || name.empty())
    {
        return(QString());
    }

    games->UserChose();

    const bool fans_follow = ApplyLook(name, SavedLook(name));

    SetStartupProfile(name);

    emit ProfilesChanged();
    emit BootLightingSaved();

    return(fans_follow ? QString() : QString("Your fans stay as they are: TrapShack isn't running them."));
}

bool TrapShackWindow::ApplyLook(const std::string& name, const QVariantMap& look)
{
    lighting_page->DropPending();
    boot_save_timer.stop();
    lighting_dirty = false;

    /*-----------------------------------------------------*\
    | A look saved with a synced effect brings the sync     |
    | engine back; anything else must not be drawn over, so |
    | the engine lets go before the profile loads           |
    \*-----------------------------------------------------*/
    const bool synced = !look.isEmpty() && lighting_page->LookIsSynced(look);

    if(!synced)
    {
        lighting_page->ReleaseSync();
    }

    ResourceManager::get()->GetProfileManager()->LoadProfile(name);

    if(!look.isEmpty())
    {
        lighting_page->RestoreLook(look);
    }

    if(screens != nullptr && look.contains("screens"))
    {
        screens->RestoreLook(look.value("screens").toList());
    }

    return(!look.contains("fans") || fans_page->RestoreFans(look.value("fans").toByteArray()));
}

/*---------------------------------------------------------*\
| Why a look can't have this name ("" when it can)          |
\*---------------------------------------------------------*/
static QString LookFile(const std::string& name) { return(QString::fromStdString(StringUtils::make_filename(name)).trimmed().toLower()); }

static QString LookNameProblem(const QString& name)
{
    if(name.isEmpty())
    {
        return("Give your profile a name first.");
    }

    if(name.length() > 48)
    {
        return("Keep the name under 48 characters.");
    }

    /* Each look is a file: most signs are left out of its name, and Windows takes no quotation marks */
    if(LookFile(name.toStdString()).isEmpty() || name.contains('"'))
    {
        return("Use letters and numbers in the name.");
    }

    if(TrapShackWindow::IsHiddenProfile(name.toStdString()))
    {
        return("That name is reserved, pick another one.");
    }

    return(QString());
}

/*---------------------------------------------------------*\
| Of a profile's screens, the ones whose picture no other   |
| profile shows: a copy shares its pictures with the first  |
\*---------------------------------------------------------*/
QVariantList TrapShackWindow::OnlyIn(const std::string& name, const QVariantList& screens)
{
    QSet<QString> elsewhere;
    for(const std::string& other : UserProfiles())
    {
        if(LookFile(other) == LookFile(name)) continue;
        for(const QVariant& screen : SavedLook(other).value("screens").toList()) elsewhere << screen.toMap().value("kept").toString();
    }

    QVariantList only;
    for(const QVariant& screen : screens)
    {
        if(!elsewhere.contains(screen.toMap().value("kept").toString())) only << screen;
    }
    return(only);
}

/* Writes a profile that was read, under a name; true when it is there afterwards */
static bool StoreProfile(nlohmann::json profile, const std::string& name)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();
    NetworkClient*  client          = ResourceManager::get()->IsLocalClient() ? ResourceManager::get()->GetLocalClient() : nullptr;
    if(profile_manager == nullptr) return(false);

    profile["profile_name"] = name;
    if(client != nullptr && client->GetSupportsProfileManagerAPI())
    {
        client->ProfileManager_UploadProfile(profile.dump());
    }
    else
    {
        profile_manager->SaveProfileFromJSON(profile);
    }
    return(profile_manager->ReadProfileJSON(name).contains("controllers"));
}

static void PutLookInProfile(const std::string& name, const QVariantMap& look)
{
    WithoutLook().remove(LookKey(name));

    json profile = ResourceManager::get()->GetProfileManager()->ReadProfileJSON(name);
    if(!profile.is_object() || !profile.contains("controllers")) return;

    json kept = LookForProfile(look);
    if(profile.contains(LOOK_IN_PROFILE) && profile[LOOK_IN_PROFILE] == kept) return;
    profile[LOOK_IN_PROFILE] = std::move(kept);
    StoreProfile(std::move(profile), name);
}

bool TrapShackWindow::SaveCurrentAsProfile(const std::string& raw_name, QString* error, bool with_screens, bool with_fans)
{
    QString name    = QString::fromStdString(raw_name).trimmed();
    QString problem = LookNameProblem(name);

    if(!problem.isEmpty())
    {
        if(error) *error = problem;
        return(false);
    }

    if(ResourceManager::get()->GetRGBControllers().empty())
    {
        if(error) *error = "No devices found yet, so there is nothing to save.";
        return(false);
    }

    lighting_page->StopFinding();

    const QByteArray fans = with_fans ? fans_page->FansForProfile() : QByteArray();

    if(with_fans && fans.isEmpty())
    {
        if(error) *error = "TrapShack isn't running your fans right now. Leave them out, or turn on fan control first.";
        return(false);
    }

    /* "gaming" over "Gaming" is the same file: the look keeps the name it has */
    for(const std::string& existing : UserProfiles())
    {
        if(LookFile(existing) == LookFile(name.toStdString()))
        {
            name = QString::fromStdString(existing);
        }
    }

    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    /* It is how the PC is now, so it is the profile in use from here. The one it starts with is taken as that
       when it is saved, without the lights being sent again. A game's own profile stays until the game closes */
    if((profile_manager != nullptr) && ActiveProfile() != name.toStdString() && games->On().isEmpty())
    {
        profile_manager->ClearActiveProfile();
        SetStartupProfile(name.toStdString());
    }

    if((profile_manager == nullptr) || !profile_manager->SaveProfile(name.toStdString()))
    {
        if(error) *error = "The profile could not be saved.";
        return(false);
    }

    const QVariantList replaced = SavedLook(name.toStdString()).value("screens").toList();
    QVariantMap        look     = lighting_page->ExportLook();
    if(with_screens && screens != nullptr)
    {
        look["screens"] = screens->ForLook(replaced);
    }
    if(with_fans)
    {
        look["fans"] = fans;
    }

    TrapShackTheme::Settings()->setValue(LookKey(name.toStdString()), look);
    TrapShackTheme::Settings()->sync();
    PutLookInProfile(name.toStdString(), look);

    if(screens != nullptr)
    {
        screens->ForgetLook(OnlyIn(name.toStdString(), replaced), look.value("screens").toList());
    }

    emit ProfilesChanged();
    return(true);
}

void TrapShackWindow::PutLooksInProfiles()
{
    const std::vector<std::string> profiles = UserProfiles();
    if(profiles.empty() || TrapShackTheme::Settings()->value("profiles/keep_looks", false).toBool()) return;

    for(const std::string& name : profiles)
    {
        const QVariantMap look = SavedLook(name);
        if(look.contains("effect")) PutLookInProfile(name, look);
    }
    TrapShackTheme::Settings()->setValue("profiles/keep_looks", true);
}

/*---------------------------------------------------------*\
| The same profile again, screens and fans included, under  |
| a free name. The new name, or empty with the reason why   |
\*---------------------------------------------------------*/
std::string TrapShackWindow::CopyProfile(const std::string& name, QString* error)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();
    nlohmann::json  profile         = (profile_manager != nullptr) ? profile_manager->ReadProfileJSON(name) : nlohmann::json();

    if(!profile.is_object() || !profile.contains("controllers"))
    {
        if(error) *error = "That profile couldn't be read, so it wasn't copied.";
        return("");
    }

    const std::vector<std::string> all   = UserProfiles();
    const auto                     taken = [&all](const std::string& as)
    {
        return(std::any_of(all.begin(), all.end(), [&as](const std::string& existing) { return(LookFile(existing) == LookFile(as)); }));
    };
    std::string copy = name + " copy";
    for(int i = 2; taken(copy); i++) copy = name + " copy " + std::to_string(i);

    if(!StoreProfile(profile, copy))
    {
        if(error) *error = "The copy couldn't be saved.";
        return("");
    }

    const QVariant look = TrapShackTheme::Settings()->value(LookKey(name));
    if(look.isValid()) TrapShackTheme::Settings()->setValue(LookKey(copy), look);

    emit ProfilesChanged();
    return(copy);
}

/*---------------------------------------------------------*\
| Rename: the look is copied under its new name (in the     |
| background service when the app is connected to it), its  |
| lighting-page state and "at startup" follow it, then the  |
| old name goes                                             |
\*---------------------------------------------------------*/
bool TrapShackWindow::RenameProfile(const std::string& old_name, const std::string& raw_name, QString* error)
{
    QString         name            = QString::fromStdString(raw_name).trimmed();
    QString         problem         = LookNameProblem(name);
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(!problem.isEmpty())
    {
        if(error) *error = problem;
        return(false);
    }

    if(name.toStdString() == old_name)
    {
        return(true);
    }

    for(const std::string& existing : UserProfiles())
    {
        if(LookFile(existing) == LookFile(name.toStdString()) && existing != old_name)
        {
            if(error) *error = QString("You already have a profile called %1.").arg(QString::fromStdString(existing));
            return(false);
        }
    }

    nlohmann::json profile = (profile_manager != nullptr) ? profile_manager->ReadProfileJSON(old_name) : nlohmann::json();

    if(!profile.is_object() || !profile.contains("controllers"))
    {
        if(error) *error = "That look couldn't be read, so it wasn't renamed.";
        return(false);
    }

    auto store = [&](const std::string& as) { return(StoreProfile(profile, as)); };

    /*-----------------------------------------------------*\
    | Only the capitals changed: on Windows both names are  |
    | the same file, so the old one has to go first         |
    \*-----------------------------------------------------*/
    const bool same_file = LookFile(old_name) == LookFile(name.toStdString());

    if(same_file)
    {
        profile_manager->DeleteProfile(old_name);
    }

    if(!store(name.toStdString()))
    {
        if(same_file)
        {
            store(old_name);
        }
        if(error) *error = "The renamed look couldn't be saved.";
        return(false);
    }

    bool     was_startup = (StartupProfile() == old_name);
    QVariant look        = TrapShackTheme::Settings()->value(LookKey(old_name));

    if(look.isValid())
    {
        TrapShackTheme::Settings()->setValue(LookKey(name.toStdString()), look);
    }

    if(was_startup)
    {
        SetStartupProfile(name.toStdString());
    }
    games->Renamed(QString::fromStdString(old_name), name);

    if(!same_file)
    {
        profile_manager->DeleteProfile(old_name);
    }
    TrapShackTheme::Settings()->remove(LookKey(old_name));
    TrapShackTheme::Settings()->sync();

    emit ProfilesChanged();
    return(true);
}

/*---------------------------------------------------------*\
| A game's profile                                          |
|                                                           |
|   Everything as it is goes into a hidden profile first,   |
|   changes nobody saved included. What the PC starts with  |
|   stays what it was                                       |
\*---------------------------------------------------------*/
QVariantMap TrapShackWindow::KeepBeforeGame()
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager == nullptr || ResourceManager::get()->GetRGBControllers().empty())
    {
        return(QVariantMap());
    }

    if(lighting_dirty || boot_save_timer.isActive())
    {
        boot_save_timer.stop();
        SaveBootLightingNow();
    }

    const QString     active = QString::fromStdString(ActiveProfile());
    const bool        saved  = !active.isEmpty() && !IsHiddenProfile(active.toStdString()) && !bridge->ProfileDiffers();
    const std::string name   = BeforeGameName();

    SaveHidden(name);
    if(!profile_manager->ReadProfileJSON(name).contains("controllers"))
    {
        return(QVariantMap());
    }

    const QByteArray fans = fans_page->FansForProfile();
    QVariantMap      look = lighting_page->ExportLook();
    if(screens != nullptr) look["screens"] = screens->ForLook(SavedLook(name).value("screens").toList());
    if(!fans.isEmpty())    look["fans"]    = fans;
    TrapShackTheme::Settings()->setValue(LookKey(name), look);

    return(QVariantMap { { "active", saved ? active : QString() }, { "startup", QString::fromStdString(StartupProfile()) } });
}

void TrapShackWindow::ApplyForGame(const std::string& name)
{
    ApplyLook(name, SavedLook(name));
    emit ProfilesChanged();
}

bool TrapShackWindow::RestoreBeforeGame(const QVariantMap& before)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager == nullptr || ResourceManager::get()->GetRGBControllers().empty())
    {
        return(false);
    }

    const std::vector<std::string> all    = UserProfiles();
    const auto                     exists = [&all](const std::string& name) { return(std::find(all.begin(), all.end(), name) != all.end()); };
    const std::string              active = before.value("active").toString().toStdString(), startup = before.value("startup").toString().toStdString();

    /* A saved profile nothing had changed comes back under its own name */
    ApplyLook(exists(active) ? active : BeforeGameName(), SavedLook(BeforeGameName()));

    if(!exists(startup))
    {
        StoreProfile(profile_manager->ReadProfileJSON(BeforeGameName()), BootProfileName());
    }
    SetStartupProfile(exists(startup) ? startup : BootProfileName());

    emit ProfilesChanged();
    emit BootLightingSaved();
    return(true);
}

void TrapShackWindow::DeleteProfile(const std::string& name)
{
    ProfileManager* profile_manager = ResourceManager::get()->GetProfileManager();

    if(profile_manager == nullptr)
    {
        return;
    }

    bool was_startup = (StartupProfile() == name);

    if(screens != nullptr)
    {
        screens->ForgetLook(OnlyIn(name, SavedLook(name).value("screens").toList()));
    }

    profile_manager->DeleteProfile(name);
    TrapShackTheme::Settings()->remove(LookKey(name));
    games->Deleted(QString::fromStdString(name));

    /*-----------------------------------------------------*\
    | Keep startup pointing at something that exists        |
    \*-----------------------------------------------------*/
    if(was_startup)
    {
        SaveBootLightingNow();
    }
}

/*---------------------------------------------------------*\
| Background service                                        |
\*---------------------------------------------------------*/
bool TrapShackWindow::ServiceSupported()
{
#ifdef _WIN32
    return(true);
#else
    return(false);
#endif
}

bool TrapShackWindow::ServiceInstalled()
{
#ifdef _WIN32
    return(TrapShackService::IsInstalled());
#else
    return(false);
#endif
}

bool TrapShackWindow::ServiceBusy()
{
    return(service_busy);
}

/*---------------------------------------------------------*\
| Health banner                                             |
|                                                           |
|   One quiet line, only when something needs you:         |
|   devices that stopped responding, Fan Control not        |
|   running, or things that stop lights from working.       |
\*---------------------------------------------------------*/
QWidget* TrapShackWindow::BuildHealthBanner()
{
    health_banner = new QWidget(this);

    QVBoxLayout* outer = new QVBoxLayout(health_banner);
    outer->setContentsMargins(32, 18, 32, 0);

    QFrame*      frame = new QFrame(health_banner);
    QHBoxLayout* row   = new QHBoxLayout(frame);

    frame->setObjectName("HealthBanner");
    row->setContentsMargins(18, 12, 12, 12);
    row->setSpacing(12);

    health_text = TrapShackUi::MakeLabel("", "CardText", frame);
    health_text->setWordWrap(true);

    health_action = new QPushButton(frame);
    health_second = new QPushButton(frame);
    QPushButton* dismiss = new QPushButton("Dismiss", frame);

    TrapShackUi::SetVariant(health_second, "ghost");
    TrapShackUi::SetVariant(dismiss, "ghost");

    for(QPushButton* button : { health_action, health_second, dismiss })
    {
        button->setCursor(Qt::PointingHandCursor);
    }

    connect(health_action, &QPushButton::clicked, this, [this]() { if(health_run) health_run(); QTimer::singleShot(1500, this, [this]() { UpdateHealth(); }); });
    connect(health_second, &QPushButton::clicked, this, [this]() { if(health_second_run) health_second_run(); UpdateHealth(); });
    connect(dismiss, &QPushButton::clicked, this, [this]()
    {
        health_dismissed = health_signature;
        health_banner->hide();
    });

    /*-----------------------------------------------------*\
    | A small amber "!" so the banner reads as a heads-up   |
    \*-----------------------------------------------------*/
    QLabel* mark = new QLabel("!", frame);
    mark->setObjectName("HealthMark");
    mark->setFixedSize(24, 24);
    mark->setAlignment(Qt::AlignCenter);

    row->addWidget(mark, 0, Qt::AlignVCenter);
    row->addSpacing(4);
    row->addWidget(health_text, 1);
    row->addWidget(health_second, 0, Qt::AlignVCenter);
    row->addWidget(health_action, 0, Qt::AlignVCenter);
    row->addWidget(dismiss, 0, Qt::AlignVCenter);
    outer->addWidget(frame);

    health_banner->hide();

    /*-----------------------------------------------------*\
    | Fan Control check: one tiny request every 30 s        |
    \*-----------------------------------------------------*/
    fan_probe = new TrapShackFanClient(this);

    connect(fan_probe, &TrapShackFanClient::Reply, this, [this](QJsonObject reply)
    {
        fan_misses = 0;

        if(reply.value("ok").toBool(true))
        {
            /* A pump or VRM fan runs with fan control off too */
            const QJsonArray list = reply.value("fans").toArray();
            const bool       runs = std::any_of(list.begin(), list.end(), [](const QJsonValue& fan) { return(fan.toObject().value("software").toBool()); });
            TrapShackTheme::Settings()->setValue("health/fans_enabled", runs || reply.value("enabled").toBool(false));
            stopped_pump = reply.value("pump_stopped").toString();
        }

        UpdateHealth();
    });

    connect(fan_probe, &TrapShackFanClient::Unreachable, this, [this]()
    {
        fan_misses++;
        UpdateHealth();
    });

    health_timer.setInterval(30000);
    connect(&health_timer, &QTimer::timeout, this, [this]()
    {
        if(isMinimized() || !isVisible())
        {
            return;
        }

        devices_page->RefreshNotices();
        CheckForUpdates(false);

        /*---------------------------------------------*\
        | An update found while the window was hidden   |
        | (started in the tray at sign-in) pops up the  |
        | first time the window is opened               |
        \*---------------------------------------------*/
        if(update_state == UPDATE_AVAILABLE && !update_prompted && !update_version.isEmpty()
        && TrapShackTheme::Settings()->value("updates/skipped").toString() != update_version)
        {
            update_prompted = true;
            ShowUpdate();
        }

#ifdef _WIN32
        if(IsServiceMode() && TrapShackTheme::Settings()->value("health/fans_enabled", false).toBool())
        {
            fan_probe->RequestStatus();
        }
#endif

        /* Cooler alerts arrive with the next answer */
        if(screens != nullptr)
        {
            screens->refresh();
        }

        UpdateHealth(true);
    });

    connect(devices_page, &TrapShackDevicesPage::NoticesChanged, this, [this]() { UpdateHealth(); });

    connect(this, &TrapShackWindow::DevicesChanged, this, [this]()
    {
        if(!detecting && !first_detection)
        {
            RememberDevices();
        }

        UpdateHealth();
    });

    started.start();

    return(health_banner);
}

/*---------------------------------------------------------*\
| Devices seen on this PC, so one that disappears is noticed |
\*---------------------------------------------------------*/
void TrapShackWindow::RememberDevices()
{
    QSettings*  settings = TrapShackTheme::Settings();
    QStringList known    = settings->value("health/known_devices").toStringList();
    const bool  first    = known.isEmpty();     /* the first look at this PC: everything is new */
    bool        changed  = false;
    QStringList fresh_ones;
    int         following = 0;

    for(RGBController* controller : Controllers())
    {
        QString key = QString::fromStdString(TrapShackLighting::ControllerKey(controller));
        bool    found = false;

        for(QString& entry : known)
        {
            if(entry.section(QChar('\t'), 0, 0) == key)
            {
                QString fresh = key + QStringLiteral("\t") + TrapShackNames::Name(controller);
                if(entry != fresh) { entry = fresh; changed = true; }
                found = true;
            }
        }

        if(!found)
        {
            known.append(key + QStringLiteral("\t") + TrapShackNames::Name(controller));
            fresh_ones.append(TrapShackNames::Name(controller));
            following += LightingPage()->DeviceIncluded(key) ? 1 : 0;
            changed = true;
        }
    }

    while(known.size() > 64)
    {
        known.removeFirst();
        changed = true;
    }

    if(changed)
    {
        settings->setValue("health/known_devices", known);
    }

    if(!first && !fresh_ones.isEmpty())
    {
        const bool one = fresh_ones.size() == 1;
        QString    words = one ? fresh_ones.first() + " is new here" : QString("%1 new devices found").arg(fresh_ones.size());

        if(following == fresh_ones.size())
        {
            words += one ? ". It follows your main look" : ". They follow your main look";
        }
        emit NewDevices(words);
    }
}

void TrapShackWindow::UpdateHealth(bool tick)
{
    if(health_banner == nullptr)
    {
        return;
    }

    QString                 id;
    QString                 text;
    QString                 action;
    QString                 second;
    std::function<void()>   run;
    std::function<void()>   run_second;

    /*-----------------------------------------------------*\
    | 0. A cooler's pump stopped or its liquid runs hot:    |
    |    the one thing here that can hurt the PC            |
    \*-----------------------------------------------------*/
    if(screens != nullptr)
    {
        for(const QVariant& entry : screens->Coolers())
        {
            const QVariantMap cooler = entry.toMap();
            const QString     alert  = cooler.value("alert").toString();
            const QString     name   = cooler.value("name").toString();

            if(id.isEmpty() && (alert == "pump_stopped" || alert == "liquid_hot"))
            {
                id     = "cooling";
                text   = (alert == "pump_stopped")
                       ? QString("%1's pump has stopped, so your CPU is barely cooled. Save your work and check the pump's cable.").arg(name)
                       : QString("%1's liquid is running hot. Check its radiator fans are spinning and nothing blocks the air.").arg(name);
                action = "Open AIO Display";
                run    = [this]() { if(bridge) emit bridge->pageRequested("aio"); };
            }
        }
    }

    /* The same for a pump on a motherboard plug, which the fan engine watches */
    if(id.isEmpty() && !stopped_pump.isEmpty())
    {
        id     = "cooling";
        text   = QString("%1 reads 0 RPM, so TrapShack runs everything at full speed. Save your work and check its cable. If it is spinning, switch it off in Fan & Pump, under Cooler.").arg(stopped_pump);
        action = "Open Fan & Pump";
        run    = [this]() { if(bridge) emit bridge->pageRequested("fans"); };
    }

    /*-----------------------------------------------------*\
    | 1. Devices that stopped responding (missing on two    |
    |    checks in a row, never during a scan or start-up)  |
    \*-----------------------------------------------------*/
    if(id.isEmpty() && !first_detection && !detecting && started.elapsed() > 25000)
    {
        QStringList known = TrapShackTheme::Settings()->value("health/known_devices").toStringList();
        QStringList present;

        for(RGBController* controller : Controllers())
        {
            present.append(QString::fromStdString(TrapShackLighting::ControllerKey(controller)));
        }

        QStringList missing;
        QStringList names;

        for(const QString& entry : known)
        {
            QString key = entry.section(QChar('\t'), 0, 0);

            if(!present.contains(key))
            {
                missing.append(key);

                if(missing_seen.contains(key))
                {
                    names.append(entry.section(QChar('\t'), 1));
                }
            }
        }

        if(tick)
        {
            missing_seen = missing;
        }

        if(!names.isEmpty())
        {
            id     = "missing";
            text   = (names.size() == 1)
                   ? QString("%1 isn't responding. Check it's plugged in, or let TrapShack forget it if you've removed it.").arg(names[0])
                   : QString("%1 and %2 aren't responding. Check they're plugged in, or forget them if you've removed them.")
                         .arg(QStringList(names.mid(0, names.size() - 1)).join(", "), names.last());
            action = "Scan Again";
            second = "Forget";
            run        = [this]() { RescanDevices(); };
            run_second = [this, names]()
            {
                QStringList known = TrapShackTheme::Settings()->value("health/known_devices").toStringList();
                QStringList kept;

                for(const QString& entry : known)
                {
                    if(!names.contains(entry.section(QChar('\t'), 1)) || !missing_seen.contains(entry.section(QChar('\t'), 0, 0)))
                    {
                        kept.append(entry);
                    }
                }

                TrapShackTheme::Settings()->setValue("health/known_devices", kept);
                missing_seen.clear();
            };
        }
    }

#ifdef _WIN32
    /*-----------------------------------------------------*\
    | 2. Fan control was on but isn't answering             |
    \*-----------------------------------------------------*/
    if(id.isEmpty() && IsServiceMode() && fan_misses >= 2 && TrapShackTheme::Settings()->value("health/fans_enabled", false).toBool())
    {
        id     = "fans";
        text   = "Fan control isn't running right now, so your motherboard runs the fans.";
        action = "Open Fan & Pump";
        run    = [this]() { NavigateTo(PAGE_FANS); };
    }
#endif

    /*-----------------------------------------------------*\
    | 3. Things that stop lights from working (details on   |
    |    the Devices page, so not repeated there)           |
    \*-----------------------------------------------------*/
    const std::vector<TrapShackDevicesPage::Notice>& notices = devices_page->Notices();

    if(id.isEmpty() && !notices.empty() && (quick != nullptr || page_stack->currentIndex() != PAGE_DEVICES))
    {
        id     = "notices";
        text   = (notices.size() == 1) ? notices[0].text
                                       : QString("%1 things are stopping some of your lights from working properly.").arg(notices.size());
        action = "Show Me";
        run    = [this]() { NavigateTo(PAGE_DEVICES); };
    }

    /*-----------------------------------------------------*\
    | 4. A newer version is ready                           |
    \*-----------------------------------------------------*/
    if(id.isEmpty() && !update_version.isEmpty())
    {
        id     = "update";
        text   = QString("TrapShack RGB %1 is ready. It takes about a minute and keeps all your settings.").arg(update_version);
        action = "See What's New";
        run    = [this]() { ShowUpdate(); };
    }

    health_signature = id + QStringLiteral("\n") + text;

    if(id.isEmpty() || health_signature == health_dismissed)
    {
        health_banner->hide();
        if(bridge) bridge->SetHealth(QString(), QString(), QString());
        return;
    }

    /* The bell has its own line for an update */
    if(bridge)
    {
        if(id == "update") bridge->SetHealth(QString(), QString(), QString());
        else               bridge->SetHealth(text, action, second);
    }

    health_text->setText(text);
    health_action->setText(action);
    health_action->setVisible(!action.isEmpty());
    health_second->setText(second);
    health_second->setVisible(!second.isEmpty());
    health_run        = run;
    health_second_run = run_second;
    health_banner->show();
}

/*---------------------------------------------------------*\
| Updates                                                   |
|                                                           |
|   A look at GitHub on start-up and every 3 hours (one     |
|   tiny request), off the interface thread. Nothing        |
|   downloads until the user says so.                       |
\*---------------------------------------------------------*/
void TrapShackWindow::CheckForUpdates(bool manual)
{
#ifdef _WIN32
    QSettings* settings = TrapShackTheme::Settings();

    if(update_checking || TrapShackSmokeTest::Enabled())
    {
        return;
    }

    if(!manual)
    {
        if(!settings->value("updates/auto", true).toBool())
        {
            return;
        }

        QDateTime last = settings->value("updates/last_check").toDateTime();
        if((last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 3 * 3600) || !update_retry.hasExpired())
        {
            return;
        }
    }

    update_checking = true;
    update_state    = UPDATE_CHECKING;
    emit UpdateStateChanged();

    std::thread([this, manual]()
    {
        TrapShackUpdater::Release release;
        QString                   error;
        bool                      ok = TrapShackUpdater::FetchLatest(release, error);

        QMetaObject::invokeMethod(this, [this, manual, ok, release, error]()
        {
            QSettings* settings = TrapShackTheme::Settings();

            update_checking = false;

            /* No internet yet, as just after the PC started: another look in ten minutes */
            if(ok) settings->setValue("updates/last_check", QDateTime::currentDateTimeUtc());
            else   update_retry.setRemainingTime(600000);

            bool newer = ok && TrapShackUpdater::IsNewer(release.version, TrapShackUpdater::CurrentVersion());

            if(newer)
            {
                update_version = release.version;
                update_url     = release.url;
                update_digest  = release.digest;
                update_size    = release.size;
                update_notes   = release.notes;
                update_state   = UPDATE_AVAILABLE;
                LOG_INFO("[TrapShack] Update available: %s", release.version.toStdString().c_str());
            }
            else if(ok)
            {
                update_state = UPDATE_CURRENT;
            }
            else
            {
                update_error = error;
                update_state = UPDATE_FAILED;
            }

            emit UpdateStateChanged();
            UpdateHealth();

            /*---------------------------------------------*\
            | Pop the update window: when asked, or once a  |
            | session on start-up unless that version was   |
            | skipped                                       |
            \*---------------------------------------------*/
            if(newer)
            {
                bool skipped = settings->value("updates/skipped").toString() == release.version;

                if(manual || (!update_prompted && !skipped && isVisible()))
                {
                    update_prompted = true;
                    ShowUpdate();
                }
            }
        }, Qt::QueuedConnection);
    }).detach();
#else
    (void)manual;
#endif
}

void TrapShackWindow::ShowUpdate(bool start_now)
{
#ifdef _WIN32
    if(update_version.isEmpty())
    {
        return;
    }

    TrapShackUpdater::Release release;
    release.version = update_version;
    release.url     = update_url;
    release.digest  = update_digest;
    release.size    = update_size;
    release.notes   = update_notes;

    TrapShackUpdateDialog* dialog = new TrapShackUpdateDialog(release, this);
    if(start_now)
    {
        dialog->StartNow();
    }

    if(quick == nullptr)
    {
        dialog->exec();
        delete dialog;
        return;
    }

    ShowPanel("Update", dialog, nullptr, "home", true);
#else
    (void)start_now;
#endif
}

void TrapShackWindow::ShowConflicts()
{
    NavigateTo(PAGE_SETTINGS);

    if(quick != nullptr && bridge != nullptr)
    {
        emit bridge->settingsSectionRequested("apps");
    }
}

void TrapShackWindow::InstallUpdate()
{
    ShowUpdate(true);
}

/*---------------------------------------------------------*\
| Setup guide                                               |
\*---------------------------------------------------------*/
void TrapShackWindow::ShowSetup()
{
    /* New look: the welcome is part of the new interface */
    if(quick != nullptr && bridge != nullptr)
    {
        emit bridge->welcomeRequested();
    }
}

/*---------------------------------------------------------*\
| Lean by default: with the background service running the  |
| lighting and fans, this window doesn't need to start at   |
| sign-in or sit in the tray. Done once; both can be turned |
| back on in Settings.                                      |
\*---------------------------------------------------------*/
void TrapShackWindow::MakeLean()
{
    QSettings* settings = TrapShackTheme::Settings();

    if(!IsServiceMode() || settings->value("behavior/lean_v1", false).toBool())
    {
        return;
    }

    settings->setValue("behavior/lean_v1", true);

    if(LaunchAtLogin())
    {
        SetLaunchAtLogin(false);
        LOG_INFO("[TrapShack] The background service keeps lighting running: the app no longer opens at sign-in");
    }

    if(KeepInTray())
    {
        SetKeepInTray(false);
    }

    settings->sync();
    emit ServiceStateChanged();
}

/*---------------------------------------------------------*\
| Older background service                                  |
\*---------------------------------------------------------*/
void TrapShackWindow::CheckServiceBuild()
{
#ifdef _WIN32
    if(service_checked || !IsServiceMode())
    {
        return;
    }

    service_checked  = true;
    service_outdated = !TrapShackService::IsCurrentBuild();

    if(!service_outdated)
    {
        return;
    }

    LOG_WARNING("[TrapShack] Background service runs another build: %ls (this app: %ls)", TrapShackService::InstalledBinaryPath().c_str(), TrapShackService::GetExePath().c_str());

    UpdateSidebarStatus();

    /*-----------------------------------------------------*\
    | Re-apply with the closest built-in effects until the  |
    | service is updated, so nothing is left dark           |
    \*-----------------------------------------------------*/
    emit DevicesChanged();
    lighting_page->Reapply();

    if(TrapShackSmokeTest::Enabled())
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Ask once per build: if an update was already accepted |
    | for this build and Windows still points elsewhere, say |
    | so in the log and don't ask again on every start      |
    \*-----------------------------------------------------*/
    QString own_build = QString::fromStdWString(TrapShackService::GetExePath()) + "|" + QFileInfo(QString::fromStdWString(TrapShackService::GetExePath())).lastModified().toString(Qt::ISODate);
    if(TrapShackTheme::Settings()->value("service/update_asked_for").toString() == own_build)
    {
        LOG_WARNING("[TrapShack] Service update was already done for this build but the service still points at %ls", TrapShackService::InstalledBinaryPath().c_str());
        return;
    }

    QTimer::singleShot(600, this, [this, own_build]()
    {
        QMessageBox box(this);
        box.setWindowTitle("TrapShack RGB");
        box.setIcon(QMessageBox::Information);
        box.setText("Your background service is from an older version.");
        box.setInformativeText("Update it so the new effects work and your lighting keeps running with the app closed. "
                               "Windows will ask for permission once.");
        QPushButton* update = box.addButton("Update Now", QMessageBox::AcceptRole);
        box.addButton("Later", QMessageBox::RejectRole);
        box.setDefaultButton(update);
        box.exec();

        if(box.clickedButton() == update)
        {
            TrapShackTheme::Settings()->setValue("service/update_asked_for", own_build);
            TrapShackTheme::Settings()->sync();
            UpdateService();
        }
    });
#endif
}

void TrapShackWindow::UpdateService()
{
#ifdef _WIN32
    if(service_busy)
    {
        return;
    }

    service_busy = true;
    UpdateSidebarStatus();
    emit ServiceStateChanged();

    boot_save_timer.stop();
    SaveBootLightingNow();

    std::thread worker([this]()
    {
        int result = TrapShackService::RunElevated(L"--service-update");

        QMetaObject::invokeMethod(this, [this, result]()
        {
            service_busy = false;

            if(result == 0)
            {
                RestartApplication("--service-handoff");
                return;
            }

            if(result != -1)
            {
                QMessageBox::warning(this, "TrapShack RGB",
                    QString("Windows did not allow the background service to be updated (error %1).").arg(result));
            }

            UpdateSidebarStatus();
            emit ServiceStateChanged();
        }, Qt::QueuedConnection);
    });

    worker.detach();
#endif
}

void TrapShackWindow::SetServiceEnabled(bool enabled)
{
#ifdef _WIN32
    if(service_busy)
    {
        return;
    }

    service_busy = true;
    emit ServiceStateChanged();

    /*-----------------------------------------------------*\
    | Make sure the newest look goes along with the switch  |
    \*-----------------------------------------------------*/
    boot_save_timer.stop();
    SaveBootLightingNow();

    std::thread worker([this, enabled]()
    {
        int result = TrapShackService::RunElevated(enabled ? L"--service-install-nostart" : L"--service-uninstall");

        QMetaObject::invokeMethod(this, [this, enabled, result]()
        {
            service_busy = false;

            if(result == 0)
            {
                /*-----------------------------------------*\
                | Hand the hardware over: this window       |
                | closes, the service starts, and the app   |
                | reopens connected to it (or on its own    |
                | when the service was removed)             |
                \*-----------------------------------------*/
                RestartApplication(enabled ? "--service-handoff" : "--wait-pid");
            }
            else
            {
                if(result != -1)
                {
                    QMessageBox::warning(this, "TrapShack RGB",
                        QString("Windows did not allow the background service to be %1 (error %2).")
                        .arg(enabled ? "installed" : "removed").arg(result));
                }

                emit ServiceStateChanged();
            }
        }, Qt::QueuedConnection);
    });

    worker.detach();
#else
    (void)enabled;
#endif
}

/* how: what the next one does first, once this one is gone. It opens on the page this one is on */
void TrapShackWindow::RestartApplication(const QString& how)
{
    if(quick != nullptr && quick->rootObject() != nullptr)
    {
        /* A device's own page and the older pages are opened from Devices, with something in them */
        const QString page = quick->rootObject()->property("page").toString();
        TrapShackTheme::Settings()->setValue("window/page", page == "devices-detail" || page == "panel" ? QString("devices") : page);
    }

    QProcess::startDetached(QCoreApplication::applicationFilePath(), { how, QString::number(QCoreApplication::applicationPid()) });

    ExitApplication();
}

/*---------------------------------------------------------*\
| Start-up options                                          |
\*---------------------------------------------------------*/
bool TrapShackWindow::LaunchAtLogin()
{
    AutoStart auto_start("TrapShack RGB");

    return(auto_start.IsAutoStartEnabled());
}

void TrapShackWindow::SetLaunchAtLogin(bool enabled)
{
    AutoStart auto_start("TrapShack RGB");

    if(enabled)
    {
        AutoStartInfo info;

        info.args       = "--startminimized";
        info.category   = "Utility;";
        info.desc       = "TrapShack RGB";
        info.icon       = "TrapShackRGB";
        info.path       = auto_start.GetExePath();

        auto_start.EnableAutoStart(info);
    }
    else
    {
        auto_start.DisableAutoStart();
    }
}

bool TrapShackWindow::KeepInTray()
{
    return(TrapShackTheme::Settings()->value("behavior/keep_in_tray", false).toBool());
}

void TrapShackWindow::SetKeepInTray(bool enabled)
{
    TrapShackTheme::Settings()->setValue("behavior/keep_in_tray", enabled);
    TrapShackTheme::Settings()->sync();

    UpdateTrayVisibility();
}

/* A window that closes to the tray always has its icon there */
bool TrapShackWindow::ShowsTrayIcon()
{
    return(KeepInTray() || TrapShackTheme::Settings()->value("behavior/tray_icon", false).toBool());
}

void TrapShackWindow::SetShowsTrayIcon(bool enabled)
{
    TrapShackTheme::Settings()->setValue("behavior/tray_icon", enabled);
    TrapShackTheme::Settings()->sync();

    UpdateTrayVisibility();
}

/*---------------------------------------------------------*\
| Devices                                                   |
\*---------------------------------------------------------*/
void TrapShackWindow::RescanDevices()
{
    std::thread rescan_thread([]()
    {
        ResourceManager::get()->RescanDevices();
    });

    rescan_thread.detach();
}

void TrapShackWindow::OpenAdvancedPage(int page)
{
    QWidget*                content = nullptr;
    QString                 title;
    std::function<bool()>   keep;       /* saves what was changed, if anything */

    switch(page)
    {
        case ADVANCED_ENGINE:
            content = new TrapShackRGBSettingsPage();
            title   = "Engine Settings";
            break;

        case ADVANCED_MANUAL_DEVICES:
        {
            ManualDevicesSettingsPage* manual = new ManualDevicesSettingsPage();
            content = manual;
            title   = "Network & Manual Devices";
            keep    = [manual]() { return(manual->saveIfChanged()); };
            break;
        }

        case ADVANCED_SUPPORTED_DEVICES:
        {
            TrapShackRGBSupportedDevicesPage* supported = new TrapShackRGBSupportedDevicesPage();
            content = supported;
            title   = "Supported Devices";
            keep    = [supported]() { return(supported->saveIfChanged()); };
            break;
        }

        case ADVANCED_LOG:
        default:
            content = new TrapShackRGBLogConsolePage();
            title   = "Log";
            break;
    }

    /* Back keeps the changes, as everywhere else in the app */
    ShowPanel(title, content, nullptr, "settings", false, [this, keep]()
    {
        if(keep && keep())
        {
            if(bridge != nullptr) emit bridge->toast("Saved. Looking for your devices");
            RescanDevices();
        }
    });
}
