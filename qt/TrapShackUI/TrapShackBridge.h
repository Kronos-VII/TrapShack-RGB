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
#include <QObject>
#include <QRectF>
#include <QVariantList>

class TrapShackWindow;

class TrapShackBridge : public QObject
{
    Q_OBJECT

    /* Look */
    Q_PROPERTY(QColor  accent      READ Accent      NOTIFY lookChanged)
    Q_PROPERTY(QColor  glow        READ Glow        NOTIFY lookChanged)
    Q_PROPERTY(int     effect      READ Effect      NOTIFY lookChanged)
    Q_PROPERTY(QString effectName  READ EffectName  NOTIFY lookChanged)
    Q_PROPERTY(QColor  color       READ Color       NOTIFY lookChanged)
    Q_PROPERTY(int     brightness  READ Brightness  NOTIFY lookChanged)
    Q_PROPERTY(int     speed       READ Speed       NOTIFY lookChanged)
    Q_PROPERTY(bool    isOn        READ IsOn        NOTIFY lookChanged)
    Q_PROPERTY(bool    usesColor   READ UsesColor   NOTIFY lookChanged)
    Q_PROPERTY(bool    usesSpeed   READ UsesSpeed   NOTIFY lookChanged)
    Q_PROPERTY(QString lookTitle   READ LookTitle   NOTIFY lookChanged)
    Q_PROPERTY(QString lookDetail  READ LookDetail  NOTIFY lookChanged)
    Q_PROPERTY(QVariantList effects     READ Effects     CONSTANT)
    Q_PROPERTY(QVariantList quickColors READ QuickColors CONSTANT)

    /* Devices */
    Q_PROPERTY(QVariantList devices READ Devices NOTIFY devicesChanged)
    Q_PROPERTY(int     deviceCount READ DeviceCount NOTIFY devicesChanged)
    Q_PROPERTY(bool    scanning    READ Scanning    NOTIFY devicesChanged)

    /* Fans */
    Q_PROPERTY(QVariantList fans   READ Fans        NOTIFY fansChanged)
    Q_PROPERTY(QString fanPreset   READ FanPreset   NOTIFY fansChanged)
    Q_PROPERTY(bool    fansEnabled READ FansEnabled NOTIFY fansChanged)
    Q_PROPERTY(bool    fanSync     READ FanSync     NOTIFY fansChanged)
    Q_PROPERTY(double  cpuTemp     READ CpuTemp     NOTIFY fansChanged)
    Q_PROPERTY(double  gpuTemp     READ GpuTemp     NOTIFY fansChanged)
    Q_PROPERTY(QString cpuName     READ CpuName     NOTIFY fansChanged)
    Q_PROPERTY(QString gpuName     READ GpuName     NOTIFY fansChanged)
    Q_PROPERTY(QString fansProblem READ FansProblem NOTIFY fansChanged)
    Q_PROPERTY(QString fansProblemText READ FansProblemText NOTIFY fansChanged)

    /* App */
    Q_PROPERTY(bool    serviceOn   READ ServiceOn   NOTIFY statusChanged)
    Q_PROPERTY(QString healthText  READ HealthText  NOTIFY healthChanged)
    Q_PROPERTY(QString healthAction READ HealthAction NOTIFY healthChanged)
    Q_PROPERTY(QString healthSecond READ HealthSecond NOTIFY healthChanged)
    Q_PROPERTY(QString version     READ Version     CONSTANT)
    Q_PROPERTY(QString updateVersion READ UpdateVersion NOTIFY statusChanged)

public:
    explicit TrapShackBridge(TrapShackWindow* window);

    QColor          Accent() const;
    QColor          Glow() const;
    int             Effect() const;
    QString         EffectName() const;
    QColor          Color() const;
    int             Brightness() const;
    int             Speed() const;
    bool            IsOn() const;
    bool            UsesColor() const;
    bool            UsesSpeed() const;
    QString         LookTitle() const;
    QString         LookDetail() const;
    QVariantList    Effects() const;
    QVariantList    QuickColors() const;

    QVariantList    Devices() const;
    int             DeviceCount() const;
    bool            Scanning() const        { return(scanning); }

    QVariantList    Fans() const;
    QString         FanPreset() const;
    bool            FansEnabled() const;
    bool            FanSync() const;
    double          CpuTemp() const;
    double          GpuTemp() const;
    QString         CpuName() const;
    QString         GpuName() const;
    QString         FansProblem() const;
    QString         FansProblemText() const;

    bool            ServiceOn() const;
    QString         HealthText() const      { return(health_text); }
    QString         HealthAction() const    { return(health_action); }
    QString         HealthSecond() const    { return(health_second); }
    QString         Version() const;
    QString         UpdateVersion() const;

    /*-----------------------------------------------------*\
    | Set by the window                                     |
    \*-----------------------------------------------------*/
    void            SetHealth(const QString& text, const QString& action, const QString& second);
    void            SetScanning(bool now) { scanning = now; emit devicesChanged(); }

    /*-----------------------------------------------------*\
    | Actions                                               |
    \*-----------------------------------------------------*/
    Q_INVOKABLE void    applyColor(const QColor& color);
    Q_INVOKABLE void    applyEffect(int effect);
    Q_INVOKABLE void    setBrightness(int value);
    Q_INVOKABLE void    setSpeed(int value);
    Q_INVOKABLE void    power();
    Q_INVOKABLE void    openPage(const QString& page);
    Q_INVOKABLE void    openDevice(int index);
    Q_INVOKABLE void    rescan();
    Q_INVOKABLE void    setFanPreset(const QString& key);
    Q_INVOKABLE void    setFansEnabled(bool on);
    Q_INVOKABLE void    setFanSync(bool on);
    Q_INVOKABLE void    setFanSource(const QString& id, const QString& source);
    Q_INVOKABLE void    identifyFan(const QString& id);
    Q_INVOKABLE void    healthRun();
    Q_INVOKABLE void    healthRunSecond();
    Q_INVOKABLE void    healthDismiss();
    Q_INVOKABLE void    showUpdate();
    Q_INVOKABLE void    setClassicArea(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void    pollFans();

signals:
    void            lookChanged();
    void            devicesChanged();
    void            fansChanged();
    void            statusChanged();
    void            healthChanged();
    void            pageRequested(QString page);

private:
    TrapShackWindow*    window;
    bool                scanning = false;
    QString             health_text;
    QString             health_action;
    QString             health_second;
};
