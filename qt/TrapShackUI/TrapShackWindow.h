/*---------------------------------------------------------*\
| TrapShackWindow.h                                         |
|                                                           |
|   Main window of TrapShack RGB: sidebar navigation,       |
|   Lighting / Devices / Profiles / Settings pages, tray    |
|   icon, boot-lighting persistence and service hand-over   |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>

#include <QtGlobal>
#include <QMainWindow>
#include <QStringList>
#include <functional>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QSystemTrayIcon>
#include <QTimer>

#include "RGBController.h"
#include "SuspendResume.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
typedef qintptr TrapShackNativeResult;
#else
typedef long    TrapShackNativeResult;
#endif

class QLabel;
class QPushButton;
class QMenu;
class QStackedWidget;
class TrapShackNavButton;
class TrapShackLightingPage;
class TrapShackFanClient;
class TrapShackDevicesPage;
class TrapShackEffectsPage;
class TrapShackFansPage;
class TrapShackGlowPreview;
class QSlider;
class TrapShackProfilesPage;

class TrapShackWindow : public QMainWindow, private SuspendResumeListener
{
    Q_OBJECT

public:
    explicit TrapShackWindow(QWidget* parent = nullptr);
    ~TrapShackWindow();

    /*-----------------------------------------------------*\
    | Name of the hidden profile that holds "whatever you   |
    | applied last".  The service loads it at boot.         |
    \*-----------------------------------------------------*/
    static const char*              BootProfileName();
    static bool                     IsBootProfile(const std::string& name);

    /* Another hidden one: how everything was before a game's profile came on */
    static const char*              BeforeGameName();
    static bool                     IsHiddenProfile(const std::string& name);

    /*-----------------------------------------------------*\
    | Single instance: returns true if another window was   |
    | found and brought to the front (caller should exit)   |
    \*-----------------------------------------------------*/
    static bool                     ActivateExistingInstance();
    static void                     StandIn(QWidget* window);
    static bool                     AskedToShow(void* message);

    void                            StartMinimized();

    /*-----------------------------------------------------*\
    | Automatic updates. manual = the user asked, so say    |
    | the result either way.                                |
    \*-----------------------------------------------------*/
    void                            CheckForUpdates(bool manual);

    /*-----------------------------------------------------*\
    | Settings > Other RGB apps                             |
    \*-----------------------------------------------------*/
    void                            ShowConflicts();

    /*-----------------------------------------------------*\
    | The new (Qt Quick) interface hosts the pages that     |
    | haven't moved over yet in this area                   |
    \*-----------------------------------------------------*/
    bool                            ModernUi() const    { return(quick != nullptr); }
    class QQuickWidget*             QuickView() const   { return(quick); }
    QString                         ModernUiErrors() const { return(modern_errors); }
    qint64                          BuildMs() const        { return(build_ms); }
    QStringList                     InterfaceWarnings() const { return(interface_warnings); }
    class TrapShackBridge*          Bridge() const         { return(bridge); }
    class TrapShackScreens*         Screens() const        { return(screens); }
    void                            ShowClassicPage(const QString& page);   /* "" hides it */
    void                            SetClassicArea(const QRectF& area);
    void                            HealthRun(bool second);
    void                            HealthDismiss();
    bool                            OpenDeviceAt(int index);

    /*-----------------------------------------------------*\
    | A page-sized panel inside the app (instead of a       |
    | separate window) with Back; on_close runs             |
    | when it goes. Falls back to a window in the old look  |
    \*-----------------------------------------------------*/
    void                            ShowPanel(const QString& title, QWidget* content, std::function<void()> on_close = nullptr, const QString& return_page = QString(), bool own_buttons = false,
                                              std::function<void()> on_leave = nullptr,      /* on_leave: while the content is still there */
                                              const QString& note = QString());               /* a word on it, beside its name */
    void                            ClosePanel();

    /*-----------------------------------------------------*\
    | Our own title bar (drawn by the new interface), with  |
    | Windows still handling move, snap, resize and shadow  |
    \*-----------------------------------------------------*/
    bool                            CustomFrame() const     { return(custom_frame); }
    void                            SetTitleBarLayout(qreal height, const QVector<QRectF>& holes, const QRectF& max_button);
    bool                            MaxButtonHover() const  { return(max_hover); }
    void                            ToggleMaximized();
    void                            InstallUpdate();
    void                            ShowUpdate(bool start_now = false);

    enum UpdateState { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_CURRENT, UPDATE_AVAILABLE, UPDATE_FAILED };
    UpdateState                     GetUpdateState() const   { return(update_state); }
    QString                         UpdateVersion() const    { return(update_version); }
    QString                         UpdateError() const      { return(update_error); }

    /*-----------------------------------------------------*\
    | Shared state for the pages                            |
    \*-----------------------------------------------------*/
    std::vector<RGBController*>     Controllers();
    bool                            IsServiceMode();
    bool                            IsDetecting();

    void                            ScheduleBootSave();
    void                            SaveBootLightingNow();
    void                            MarkLightingDirty();

    QString                         ApplyProfile(const std::string& name);      /* what it couldn't bring back, in words; "" when all of it */

    /* For TrapShackGames. What KeepBeforeGame says is what RestoreBeforeGame needs; empty: nothing could be kept */
    QVariantMap                     KeepBeforeGame();
    void                            ApplyForGame(const std::string& name);
    bool                            RestoreBeforeGame(const QVariantMap& before);
    class TrapShackGames*           Games() { return(games); }

    bool                            SaveCurrentAsProfile(const std::string& name, QString* error, bool with_screens = true, bool with_fans = false);
    QVariantList                    OnlyIn(const std::string& name, const QVariantList& screens);
    std::string                     CopyProfile(const std::string& name, QString* error);
    bool                            RenameProfile(const std::string& old_name, const std::string& name, QString* error);
    static QVariantMap              SavedLook(const std::string& name);         /* out of the profile itself when the app's settings don't have it */
    void                            PutLooksInProfiles();                       /* once: into the profiles saved before they kept their own */
    void                            DeleteProfile(const std::string& name);
    std::vector<std::string>        UserProfiles();
    std::string                     ActiveProfile();
    std::string                     StartupProfile();

    bool                            ServiceSupported();
    bool                            ServiceInstalled();
    bool                            ServiceBusy();
    void                            SetServiceEnabled(bool enabled);

    /*-----------------------------------------------------*\
    | The background service runs an older build: it does   |
    | not know newer effects. Update re-points it at this   |
    | build (one UAC prompt) and hands the hardware over.   |
    \*-----------------------------------------------------*/
    bool                            ServiceOutdated() const { return(service_outdated); }
    void                            UpdateService();

    /*-----------------------------------------------------*\
    | Whether the effect engine that owns the devices can   |
    | draw what this app asks for                           |
    \*-----------------------------------------------------*/
    bool                            EngineAvailable() const { return(!service_outdated); }

    /*-----------------------------------------------------*\
    | First-run setup guide (also from Settings)            |
    \*-----------------------------------------------------*/
    void                            ShowSetup();
    void                            ApplyTintedIcons();

    bool                            LaunchAtLogin();
    void                            SetLaunchAtLogin(bool enabled);
    bool                            KeepInTray();
    void                            SetKeepInTray(bool enabled);
    bool                            ShowsTrayIcon();
    void                            SetShowsTrayIcon(bool enabled);

    TrapShackLightingPage*          LightingPage() { return(lighting_page); }
    TrapShackDevicesPage*           DevicesPage()  { return(devices_page); }
    TrapShackProfilesPage*          ProfilesPage() { return(profiles_page); }
    TrapShackFansPage*              FansPage()     { return(fans_page); }

    void                            RescanDevices();
    void                            RestartApplication(const QString& how);
    void                            OpenAdvancedPage(int page);

    void                            ShowFromTray();

    /*-----------------------------------------------------*\
    | The small window with temperatures for while you play.|
    | The pages are put away meanwhile, so next to nothing  |
    | is kept in memory; the way back opens the same page   |
    \*-----------------------------------------------------*/
    void                            OpenGamingView(bool quietly = false);  /* quietly: the game keeps the keyboard */
    void                            LeaveGamingView();
    void                            Rest();                                /* hidden for a while: the pages give their memory back */
    class TrapShackGamingView*      GamingView() const      { return(gaming_view); }
    void                            NavigateTo(int page);

    enum
    {
        PAGE_LIGHTING,
        PAGE_EFFECTS,
        PAGE_DEVICES,
        PAGE_FANS,
        PAGE_PROFILES,
        PAGE_SETTINGS,
        PAGE_HOME,
        PAGE_COUNT
    };

    enum
    {
        ADVANCED_ENGINE,
        ADVANCED_MANUAL_DEVICES,
        ADVANCED_SUPPORTED_DEVICES,
        ADVANCED_LOG
    };

signals:
    void                            DevicesChanged();
    void                            NewDevices(QString words);  /* seen for the first time on this PC */
    void                            ProfilesChanged();
    void                            DetectionStateChanged(bool running, int percent, QString text);
    void                            BootLightingSaved();
    void                            ServiceStateChanged();
    void                            UpdateStateChanged();
    void                            FrameStateChanged();

public slots:
    /*-----------------------------------------------------*\
    | Invoked (queued) from engine callbacks                |
    \*-----------------------------------------------------*/
    void                            onDeviceListUpdated();
    void                            onDetectionStarted();
    void                            onDetectionProgressUpdated();
    void                            onDetectionEnded();
    void                            onProfileListUpdated();
    void                            onShowDialogMessage(QString message);

protected:
    void                            closeEvent(QCloseEvent* event) override;
    void                            changeEvent(QEvent* event) override;
    void                            showEvent(QShowEvent* event) override;
    void                            hideEvent(QHideEvent* event) override;
    bool                            nativeEvent(const QByteArray& event_type, void* message, TrapShackNativeResult* result) override;

private slots:
    void                            onBootSaveTimer();
    void                            onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void                            onAccentChanged();

private:
    void                            RegisterSettingsSchemas();
    void                            BuildInterface();
    QWidget*                        BuildSidebar();
    void                            BuildTray();
    void                            UpdateTrayMenu();
    void                            UpdateTrayState();
    void                            UpdateTrayVisibility();
    void                            UpdateSidebarStatus();
    void                            CheckServiceBuild();
    void                            MakeLean();

    /*-----------------------------------------------------*\
    | Health banner: shown only when something is wrong     |
    \*-----------------------------------------------------*/
    QWidget*                        BuildHealthBanner();
    void                            UpdateHealth(bool tick = false);
    void                            RememberDevices();

    QWidget*                        health_banner       = nullptr;
    QLabel*                         health_text         = nullptr;
    QPushButton*                    health_action       = nullptr;
    QPushButton*                    health_second       = nullptr;
    std::function<void()>           health_run;
    std::function<void()>           health_second_run;
    QString                         health_signature;
    QString                         health_dismissed;
    QTimer                          health_timer;
    TrapShackFanClient*             fan_probe           = nullptr;

    /* Updates */
    QString                         update_version;     /* newer release found, empty if none */
    QString                         update_url;
    QString                         update_digest;
    qint64                          update_size         = 0;
    QDeadlineTimer                  update_retry { 0 };     /* after a check that failed */
    bool                            update_checking     = false;
    QString                         update_notes;
    QString                         update_error;
    UpdateState                     update_state        = UPDATE_IDLE;
    bool                            update_prompted     = false;    /* popped up once this session */
    int                             fan_misses          = 0;
    QStringList                     missing_seen;
    QElapsedTimer                   started;
    qint64                          build_ms            = 0;
    void                            SetStartupProfile(const std::string& name);
    bool                            ApplyLook(const std::string& name, const QVariantMap& look);      /* false: its fans couldn't follow */
    void                            SaveHidden(const std::string& name);
    void                            TrimMemory();
    void                            ExitApplication();
    static void                     Chrome(QWidget* window);

    void                            OnSuspend() override;
    void                            OnResume() override;

    /*-----------------------------------------------------*\
    | Interface                                             |
    \*-----------------------------------------------------*/
    QStackedWidget*                 page_stack          = nullptr;
    TrapShackNavButton*             nav_buttons[PAGE_COUNT] = { nullptr };
    class TrapShackAmbient*         ambient             = nullptr;
    class QQuickWidget*             quick               = nullptr;
    class TrapShackGamingView*      gaming_view         = nullptr;
    QString                         page_before_gaming;
    class QQuickWidget*             MakeQuickView(QWidget* host);          /* nothing in it yet */
    bool                            pages_put_away      = false;
    void                            BringPagesBack();
    void                            FollowGame();
    QString                         game_before;                            /* the game whose profile was on */
    bool                            opened_for_game     = false;
    QTimer                          rest_timer;                             /* hidden this long, the pages are put away */
    QTimer*                         away_timer          = nullptr;          /* keeps the icon's temperatures current meanwhile */
    void                            PutPagesAway();
    class TrapShackBridge*          bridge              = nullptr;
    class TrapShackScreens*         screens             = nullptr;
    class TrapShackGames*           games               = nullptr;
    QWidget*                        classic_shell       = nullptr;
    QString                         modern_errors;
    QStringList                     interface_warnings;
    QWidget*                        panel               = nullptr;
    std::function<void()>           panel_leaving;      /* while its content is still there */
    std::function<void()>           panel_closed;
    QString                         panel_return;
    bool                            custom_frame        = false;
    qreal                           title_height        = 0.0;
    QVector<QRectF>                 title_holes;
    QRectF                          max_button;
    bool                            max_hover           = false;
    bool                            max_pressed         = false;
    void                            SetupCustomFrame();
    void                            UpdateFrameMargins();
    void                            SetMaxHover(bool hover);
    void                            RunFrameTest();
    bool                            BuildModernUi(QWidget* host);

    /* Now playing bar */
    QWidget*                        BuildNowPlaying();
    void                            RefreshNowPlaying();
    TrapShackGlowPreview*           now_preview         = nullptr;
    QLabel*                         now_title           = nullptr;
    QLabel*                         now_detail          = nullptr;
    QSlider*                        now_brightness      = nullptr;
    QLabel*                         now_brightness_text = nullptr;
    QPushButton*                    now_power           = nullptr;
    TrapShackLightingPage*          lighting_page       = nullptr;
    TrapShackEffectsPage*           effects_page        = nullptr;
    TrapShackFansPage*              fans_page           = nullptr;
    QString                         stopped_pump;                       /* its name, by the fan engine; empty: none */
    TrapShackDevicesPage*           devices_page        = nullptr;
    TrapShackProfilesPage*          profiles_page       = nullptr;
    QWidget*                        status_box          = nullptr;
    QLabel*                         status_text         = nullptr;
    QLabel*                         status_detail       = nullptr;
    QPushButton*                    status_action       = nullptr;

    /*-----------------------------------------------------*\
    | Tray                                                  |
    \*-----------------------------------------------------*/
    QSystemTrayIcon*                tray_icon           = nullptr;
    QMenu*                          tray_menu           = nullptr;
    QMenu*                          tray_profiles_menu  = nullptr;
    QMenu*                          tray_cooling_menu   = nullptr;
    QMenu*                          tray_brightness_menu = nullptr;
    QAction*                        tray_readings       = nullptr;
    QAction*                        tray_lights         = nullptr;
    bool                            started_minimized   = false;

    /*-----------------------------------------------------*\
    | State                                               |
    \*-----------------------------------------------------*/
    QTimer                          boot_save_timer;
    bool                            lighting_dirty      = false;
    bool                            first_detection     = true;
    void                            FinishFirstDetection();
    bool                            detecting           = false;
    bool                            exiting             = false;
    bool                            service_busy        = false;
    bool                            service_outdated    = false;
    bool                            service_checked     = false;
};
