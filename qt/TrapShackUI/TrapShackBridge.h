/*---------------------------------------------------------*\
| TrapShackBridge.h                                         |
|                                                           |
|   What the Qt Quick interface sees as "app": the current  |
|   look, devices, fans, health and service state, plus the |
|   actions it can take. Everything goes through the same   |
|   engine the rest of TrapShack RGB uses.                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QJSValue>
#include <QMap>
#include <QObject>
#include <QRectF>
#include <QTimer>
#include <QVariantList>
#include <functional>
#include <vector>
#include "TrapShackDiagnostics.h"
#include "TrapShackFirmware.h"

class TrapShackDeviceView;
class TrapShackEyedropper;
class TrapShackWindow;

class TrapShackBridge : public QObject
{
    bool rescan_toast = false;
    bool rescan_again = false;      /* something changed while a scan was running */
    mutable QVariantList conflicts_cache;
    mutable bool         conflicts_valid = false;
    std::vector<TrapShackFirmware::Hub> hubs;       /* as last read */
    bool                 firmware_reading = false;
    QStringList          cooler_versions;             /* as last shown, after how a check with ASUS goes */
    QMap<QString, TrapShackFirmware::AsusRecord> asus;  /* cooler key -> what ASUS last said */
    Q_OBJECT

    /* Look */
    Q_PROPERTY(QColor  accent      READ Accent      NOTIFY lookChanged)
    Q_PROPERTY(bool    accentCycles  READ AccentCycles  NOTIFY lookChanged)
    Q_PROPERTY(QJSValue accentPalette READ AccentPaletteScript NOTIFY lookChanged)
    Q_PROPERTY(int     effect      READ Effect      NOTIFY lookChanged)
    Q_PROPERTY(QColor  color       READ Color       NOTIFY lookChanged)
    Q_PROPERTY(int     brightness  READ Brightness  NOTIFY lookChanged)
    Q_PROPERTY(int     speed       READ Speed       NOTIFY lookChanged)
    Q_PROPERTY(bool    reverse     READ Reverse     NOTIFY lookChanged)
    Q_PROPERTY(QColor  second      READ Second      NOTIFY lookChanged)     /* transparent: the effect runs in one color */
    Q_PROPERTY(bool    takesSecond READ TakesSecond NOTIFY lookChanged)
    Q_PROPERTY(bool    usesDirection READ UsesDirection NOTIFY lookChanged)
    Q_PROPERTY(bool    isOn        READ IsOn        NOTIFY lookChanged)
    Q_PROPERTY(QString lookTitle   READ LookTitle   NOTIFY lookChanged)     /* what the lights do, in words */
    Q_PROPERTY(bool    usesColor   READ UsesColor   NOTIFY lookChanged)
    Q_PROPERTY(bool    usesSpeed   READ UsesSpeed   NOTIFY lookChanged)
    Q_PROPERTY(bool    canUndoLook READ CanUndoLook NOTIFY lookChanged)
    Q_PROPERTY(QJSValue effects READ EffectsScript     NOTIFY effectsChanged)
    Q_PROPERTY(QJSValue quickColors READ QuickColorsScript CONSTANT)
    Q_PROPERTY(QJSValue recentColors READ RecentColorsScript NOTIFY lookChanged)
    Q_PROPERTY(QJSValue targets READ TargetsScript      NOTIFY targetsChanged)
    Q_PROPERTY(QJSValue quickLooks READ QuickLooksScript   NOTIFY quickLooksChanged)     /* favorites first; index says which one it is */
    Q_PROPERTY(QJSValue profiles READ ProfilesScript     NOTIFY profilesChanged)

    /* Devices */
    Q_PROPERTY(QJSValue devices READ DevicesScript NOTIFY devicesChanged)
    Q_PROPERTY(int     deviceCount READ DeviceCount NOTIFY devicesChanged)
    Q_PROPERTY(int     finding     READ Finding     NOTIFY findingChanged)      /* the device that blinks, by its index; -1: none */
    Q_PROPERTY(bool    scanning    READ Scanning    NOTIFY devicesChanged)
    Q_PROPERTY(bool    userScan    READ UserScan    NOTIFY devicesChanged)

    Q_PROPERTY(QJSValue peripherals READ PeripheralsScript NOTIFY peripheralsChanged)

    /* Fans */
    Q_PROPERTY(QJSValue fans READ FansScript        NOTIFY fansChanged)
    Q_PROPERTY(QString fanPreset   READ FanPreset   NOTIFY fansChanged)
    Q_PROPERTY(bool    fansEnabled READ FansEnabled NOTIFY fansChanged)
    Q_PROPERTY(bool    fanSync     READ FanSync     NOTIFY fansChanged)
    Q_PROPERTY(double  cpuTemp     READ CpuTemp     NOTIFY fansChanged)
    Q_PROPERTY(double  gpuTemp     READ GpuTemp     NOTIFY fansChanged)
    Q_PROPERTY(double  cpuLoad     READ CpuLoad     NOTIFY fansChanged)
    Q_PROPERTY(double  gpuLoad     READ GpuLoad     NOTIFY fansChanged)
    Q_PROPERTY(double  cpuPower    READ CpuPower    NOTIFY fansChanged)     /* watts; -1: unknown */
    Q_PROPERTY(double  gpuPower    READ GpuPower    NOTIFY fansChanged)
    Q_PROPERTY(double  liquidTemp  READ LiquidTemp  NOTIFY fansChanged)
    Q_PROPERTY(double  vrmTemp     READ VrmTemp     NOTIFY fansChanged)     /* the motherboard's; -1 where it reports none */
    Q_PROPERTY(QVariantMap tuning  READ Tuning      NOTIFY fansChanged)     /* finding a quiet speed: id, state, reason, percent */
    Q_PROPERTY(double  memoryUsed  READ MemoryUsed  NOTIFY fansChanged)     /* GB; -1: unknown */
    Q_PROPERTY(double  memoryTotal READ MemoryTotal NOTIFY fansChanged)
    Q_PROPERTY(QString cpuName     READ CpuName     NOTIFY fansChanged)
    Q_PROPERTY(QString gpuName     READ GpuName     NOTIFY fansChanged)
    Q_PROPERTY(QString fansProblem READ FansProblem NOTIFY fansChanged)
    Q_PROPERTY(QString fansProblemText READ FansProblemText NOTIFY fansChanged)
    Q_PROPERTY(QString fansAction READ FansAction NOTIFY fansChanged)     /* what the button that fixes it says; empty: nothing to press */
    Q_PROPERTY(QString fansNote READ FansNote NOTIFY fansChanged)

    /* App */
    Q_PROPERTY(bool    serviceOn   READ ServiceOn   NOTIFY statusChanged)
    Q_PROPERTY(QString healthText  READ HealthText  NOTIFY healthChanged)
    Q_PROPERTY(QString healthAction READ HealthAction NOTIFY healthChanged)
    Q_PROPERTY(QString healthSecond READ HealthSecond NOTIFY healthChanged)
    Q_PROPERTY(QString version     READ Version     CONSTANT)
    Q_PROPERTY(QString updateVersion READ UpdateVersion NOTIFY statusChanged)
    Q_PROPERTY(bool    customFrame READ CustomFrame NOTIFY frameChanged)
    Q_PROPERTY(bool    reducedMotion READ ReducedMotion CONSTANT)     /* Windows is set to show no animations */
    Q_PROPERTY(bool    softwareRendering READ SoftwareRendering CONSTANT)
    Q_PROPERTY(bool    demo READ Demo CONSTANT)
    Q_PROPERTY(bool    profileEdited READ ProfileEdited NOTIFY profileEditedChanged)     /* the active profile isn't as it was saved */
    Q_PROPERTY(QVariantMap device READ Device NOTIFY deviceChanged)
    Q_PROPERTY(QVariantMap settings READ Settings NOTIFY settingsChanged)
    Q_PROPERTY(QJSValue accentPresets READ AccentPresetsScript CONSTANT)
    Q_PROPERTY(QJSValue conflicts READ ConflictsScript NOTIFY conflictsChanged)
    Q_PROPERTY(QJSValue firmware READ FirmwareScript NOTIFY firmwareChanged)      /* fan controllers and coolers: their versions */
    Q_PROPERTY(bool firmwareReading READ FirmwareReading NOTIFY firmwareChanged)
    Q_PROPERTY(QVariantList notices READ Notices NOTIFY noticesChanged)          /* what keeps lights from working: text, action */
    Q_PROPERTY(bool dynamicLighting READ DynamicLighting NOTIFY conflictsChanged)
    Q_PROPERTY(bool    maximized   READ Maximized   NOTIFY frameChanged)
    Q_PROPERTY(bool    maxHover    READ MaxHover    NOTIFY frameChanged)

public:
    explicit TrapShackBridge(TrapShackWindow* window);
    QVariantList    Firmware() const;
    void            CoolersChanged();

    QColor          Accent() const;
    int             Effect() const;
    QColor          Color() const;
    int             Brightness() const;
    int             Speed() const;
    bool            Reverse() const;
    bool            UsesDirection() const;
    QColor          Second() const;
    bool            TakesSecond() const;
    int             Finding() const;
    QVariantList    Notices() const;
    bool            IsOn() const;
    QString         LookTitle() const;
    bool            UsesColor() const;
    bool            UsesSpeed() const;
    QVariantList    Effects() const;
    QVariantList    QuickColors() const;
    QStringList     RecentColors() const;
    QVariantList    Targets() const;
    bool            CustomFrame() const;
    static bool     ReducedMotion();
    bool            SoftwareRendering() const;
    QVariantMap     Device() const;
    QVariantMap     Settings() const;
    bool            AccentCycles() const;
    QVariantList    AccentPalette() const;
    QVariantList    AccentPresets() const;
    QVariantList    Conflicts() const;
    bool            DynamicLighting() const;
    bool            Maximized() const;
    bool            MaxHover() const;
    QVariantList    QuickLooks() const;
    bool            CanUndoLook() const;
    QVariantList    Profiles() const;
    bool            ProfileDiffers() const;

    QVariantList    Devices() const;
    int             DeviceCount() const;
    QVariantList    Peripherals() const;
    bool            Scanning() const        { return(scanning); }
    bool            UserScan() const        { return(rescan_toast); }
    bool            Demo() const            { return(qEnvironmentVariableIsSet("TRAPSHACK_DEMO")); }

    QVariantList    Fans() const;
    QString         DiagnosticsText() const;    /* what "Copy diagnostics" copies */
    TrapShackDiagnostics::Facts DiagnosticsFacts() const;
    QString         FanPreset() const;
    bool            FansEnabled() const;
    bool            FanSync() const;
    double          CpuTemp() const;
    double          GpuTemp() const;
    double          CpuLoad() const;
    double          GpuLoad() const;
    double          CpuPower() const;
    double          GpuPower() const;
    double          LiquidTemp() const;
    double          VrmTemp() const;
    QVariantMap     Tuning() const;
    double          MemoryUsed() const;
    double          MemoryTotal() const;
    QString         CpuName() const;
    QString         GpuName() const;
    QString         FansProblem() const;
    QString         FansProblemText() const;
    QString         FansNote() const;
    QString         FansAction() const;

    bool            ServiceOn() const;
    QString         HealthText() const      { return(health_text); }
    QString         HealthAction() const    { return(health_action); }
    QString         HealthSecond() const    { return(health_second); }
    QString         Version() const;
    QString         LitDevices() const;
    void            TellLook(const QString& what);
    TrapShackDeviceView* OwnView();
    double          Reading(const char* name) const;
    QString         UpdateVersion() const;

    /*-----------------------------------------------------*\
    | Set by the window                                     |
    \*-----------------------------------------------------*/
    void            SetHealth(const QString& text, const QString& action, const QString& second);
    void            SetEngine(class QJSEngine* now);         /* the one the interface runs on, before it reads anything */
    void            SetScanning(bool now) { scanning = now; emit devicesChanged(); }

    /*-----------------------------------------------------*\
    | Actions                                               |
    \*-----------------------------------------------------*/
    Q_INVOKABLE QVariantMap heat(const QString& kind, double celsius) const;    /* { color, word, warm, hot } of a temperature; kind: cpu, gpu, liquid or vrm */
    Q_INVOKABLE void    applyColor(const QColor& color);
    Q_INVOKABLE void    applyEffect(int effect);
    Q_INVOKABLE void    starEffect(int effect, bool on);
    Q_INVOKABLE void    starLook(int index, bool on);
    Q_INVOKABLE void    undoLook();
    Q_INVOKABLE void    setBrightness(int value);
    Q_INVOKABLE void    setSpeed(int value);
    Q_INVOKABLE void    setReverse(bool reverse);
    Q_INVOKABLE void    pickColor(const QColor& color);
    Q_INVOKABLE void    setTwoColors(bool on);
    Q_INVOKABLE void    setSecond(const QColor& color, bool settled);
    Q_INVOKABLE void    swapColors();
    Q_INVOKABLE void    pickFromScreen(const QString& who);   /* screenPicked answers, with who asked */

    /* The open device's page */
    Q_INVOKABLE QStringList deviceLeds() const;

    /* Settings */
    Q_INVOKABLE void    setSetting(const QString& key, const QVariant& value);
    Q_INVOKABLE void    setAccent(const QColor& color);
    Q_INVOKABLE void    resetAccent();
    Q_INVOKABLE void    checkUpdates();
    Q_INVOKABLE void    collectDiagnostics();
    Q_INVOKABLE void    copyDiagnostics();
    Q_INVOKABLE void    openAdvanced(const QString& which);
    Q_INVOKABLE void    fixFans();
    Q_INVOKABLE void    openDocument(const QString& file);          /* the licence or the credits, installed next to the app */
    Q_INVOKABLE void    refreshConflicts();
    Q_INVOKABLE void    ignoreConflict(const QString& id, bool ignored);
    Q_INVOKABLE void    turnOffConflict(const QString& id);
    Q_INVOKABLE void    showWelcome();
    Q_INVOKABLE void    copyText(const QString& text);
    Q_INVOKABLE void    finishWelcome(bool service, const QString& fans);

    /* Fans: a mode, curve, fixed speed or temperature source for one fan */
    Q_INVOKABLE QVariantList presetCurve(const QString& key, const QString& source) const;
    Q_INVOKABLE void    setFanMode(const QString& id, const QString& mode);
    Q_INVOKABLE void    setFanCurve(const QString& id, const QVariantList& curve, const QString& source);     /* source: what the curve is drawn against */
    Q_INVOKABLE void    setFanFixed(const QString& id, int percent);
    Q_INVOKABLE void    setFanFollow(const QString& id, const QString& source);
    Q_INVOKABLE void    renameFan(const QString& id, const QString& name);
    Q_INVOKABLE void    moveFan(const QString& id, int step);       /* -1 up, +1 down */
    Q_INVOKABLE void    setDeviceMode(int mode);
    Q_INVOKABLE void    setDeviceColor(const QColor& color);
    Q_INVOKABLE void    setDeviceBrightness(int value);
    Q_INVOKABLE void    setDeviceSpeed(int value);
    Q_INVOKABLE void    deviceColorEverywhere();
    Q_INVOKABLE void    renameDevice(const QString& name);
    Q_INVOKABLE void    paintLeds(const QVariantList& leds, const QColor& color);
    Q_INVOKABLE void    showLeds(const QStringList& colors);
    Q_INVOKABLE void    followMainLook();
    Q_INVOKABLE void    deviceAdvanced();
    Q_INVOKABLE void    minimize();
    Q_INVOKABLE void    toggleMaximize();
    Q_INVOKABLE void    closeWindow();
    Q_INVOKABLE void    setTitleBar(qreal height, const QVariantList& holes, const QVariantList& max_rect);
    Q_INVOKABLE QVariant uiSetting(const QString& key, const QVariant& fallback) const;
    Q_INVOKABLE void    setUiSetting(const QString& key, const QVariant& value);
    Q_INVOKABLE void    applyQuickLook(int index);
    Q_INVOKABLE void    applyProfile(const QString& name);
    Q_INVOKABLE QString saveProfile(const QString& name, bool with_screens, bool with_fans);     /* "" when saved, else why not */
    Q_INVOKABLE void    copyProfile(const QString& name);
    Q_INVOKABLE QString renameProfile(const QString& old_name, const QString& name);   /* "" when renamed, else why not */
    Q_INVOKABLE void    deleteProfile(const QString& name);

    /* The games and apps a profile comes on with */
    Q_INVOKABLE QVariantList openPrograms() const;                      /* those that run now: program, name, title */
    Q_INVOKABLE void    addGame(const QString& profile, const QString& program);
    Q_INVOKABLE void    browseGame(const QString& profile);
    Q_INVOKABLE void    removeGame(const QString& program);

    /* The charts' readings, for the next time the app opens */
    Q_INVOKABLE QString keptReadings() const;
    Q_INVOKABLE void    keepReadings(const QString& readings) const;
    Q_INVOKABLE void    askDay();                                       /* what the background service read while the app was closed: dayArrived */
    Q_INVOKABLE void    setTarget(const QString& key, bool included);
    Q_INVOKABLE QColor  hsv(qreal h, qreal s, qreal v) const { return(QColor::fromHsvF(qBound(0.0, h, 1.0) >= 1.0 ? 0.0 : qBound(0.0, h, 1.0), qBound(0.0, s, 1.0), qBound(0.0, v, 1.0))); }
    Q_INVOKABLE void    power();
    Q_INVOKABLE void    openPage(const QString& page);
    Q_INVOKABLE void    openDevice(int index);
    Q_INVOKABLE void    findDevice(int index);                          /* its lights blink for a few seconds; again: they stop */
    Q_INVOKABLE void    rescan();
    Q_INVOKABLE void    refreshNotices();
    Q_INVOKABLE void    runNotice(const QString& text);                 /* does what the button beside it says */
    Q_INVOKABLE void    openPairing();
    Q_INVOKABLE void    openSmartLights();
    Q_INVOKABLE void    setPeripheral(const QString& name, bool on);
    Q_INVOKABLE void    setFanPreset(const QString& key);
    Q_INVOKABLE void    setFansEnabled(bool on);
    Q_INVOKABLE void    setPartOn(const QString& id, bool on);                  /* let TrapShack run this pump or VRM fan */
    Q_INVOKABLE void    setPartPreset(const QString& id, const QString& preset);
    Q_INVOKABLE void    namePlug(const QString& id, const QString& role, const QString& cooler);     /* cooler: arctic | adjustable | unknown */
    Q_INVOKABLE void    findQuiet(const QString& id, const QString& step);      /* start | keep | stop */
    Q_INVOKABLE void    setFanSync(bool on);
    Q_INVOKABLE void    identifyFan(const QString& id);
    Q_INVOKABLE void    healthRun();
    Q_INVOKABLE void    healthRunSecond();
    Q_INVOKABLE void    healthDismiss();
    Q_INVOKABLE void    showUpdate();
    Q_INVOKABLE void    setClassicArea(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void    pollFans();
    Q_INVOKABLE bool    unseen() const;                 /* hidden, or a game or another window lies over all of it */
    Q_INVOKABLE void    openGamingView();
    Q_INVOKABLE void    readSensors(bool restart);      /* sensorsRead answers; restart: lowest and highest start over */
    Q_INVOKABLE void    readFirmware();
    Q_INVOKABLE void    askAsus();                  /* its update service checks for newer cooler firmware, without Armoury Crate */
    Q_INVOKABLE QString firmwareObstacle(const QString& route) const;              /* what has to be done before an update; "" when nothing */
    Q_INVOKABLE QString updateFirmware(const QString& id);      /* closes the app for the guide; else why not */

signals:
    void            lookChanged();
    void            quickLooksChanged();
    void            effectsChanged();
    void            devicesChanged();
    void            peripheralsChanged();
    void            fansChanged();
    void            sensorsRead(QVariantMap sensors);     /* since, parts: kind, name, readings: name, unit, heat, value, low, high */
    void            dayArrived(QString readings);
    void            statusChanged();
    void            healthChanged();
    void            pageRequested(QString page);
    void            targetsChanged();
    void            findingChanged();
    void            frameChanged();
    void            deviceChanged();
    void            toast(QString text);
    void            screenPicked(QString who, QColor color);
    void            problem(QString text);      /* something that did not work */
    void            settingsChanged();
    void            settingsSectionRequested(QString section);
    void            conflictsChanged();
    void            noticesChanged();
    void            firmwareChanged();
    void            welcomeRequested();
    void            welcomeDismissRequested();
    void            profilesChanged();
    void            profileEditedChanged();

private:
    /*-----------------------------------------------------*\
    | The lists, as the interface gets them. A list handed  |
    | over as a Qt one is asked for again for every single  |
    | entry looked at, and some take a while to put         |
    | together: opening Devices paused for seconds. These   |
    | are made once and kept until their signal             |
    \*-----------------------------------------------------*/
    QJSValue        AccentPaletteScript() const;
    QJSValue        EffectsScript() const;
    QJSValue        QuickColorsScript() const;
    QJSValue        RecentColorsScript() const;
    QJSValue        TargetsScript() const;
    QJSValue        QuickLooksScript() const;
    QJSValue        ProfilesScript() const;
    QJSValue        DevicesScript() const;
    QJSValue        PeripheralsScript() const;
    QJSValue        FansScript() const;
    QJSValue        AccentPresetsScript() const;
    QJSValue        ConflictsScript() const;
    QJSValue        FirmwareScript() const;
    bool            ProfileEdited() const   { return(profile_edited); }
    void            CompareProfile();
    bool            FirmwareReading() const { return(firmware_reading); }
    void            ReadAsus();
    void            TellAsusAnswer();
    QJSValue            Script(const char* name, const std::function<QVariant()>& make) const;
    void                Tell(void (TrapShackBridge::*changed)());   /* a list changed: every such signal is sent through here */

    mutable QHash<QByteArray, QJSValue> scripts;
    class QJSEngine*                    engine  = nullptr;     /* the interface's */
    TrapShackWindow*    window;
    TrapShackEyedropper* eyedropper = nullptr;
    QString             eyedrops_for;
    bool                scanning = false;
    bool                profile_edited = false;
    QElapsedTimer       polled;
    QTimer              edited_soon;        /* a profile takes a moment to arrive: only what stays different is a change */
    QString             health_text;
    QString             health_action;
    QString             health_second;
};
