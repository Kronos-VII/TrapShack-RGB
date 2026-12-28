/*---------------------------------------------------------*\
| TrapShackFansPage.h                                       |
|                                                           |
|   TrapShack Fan Control: presets (Quiet, Balanced,        |
|   Performance, Full speed) or your own curves, live       |
|   temperatures and every controllable fan. The fans are   |
|   driven by the background service, so they keep their   |
|   settings with the app closed.                           |
|                                                           |
|   Performance: the page only asks the service for news    |
|   while it is on screen (once a second).                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QMap>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QButtonGroup;
class QCheckBox;
class QFrame;
class QLabel;
class QPushButton;
class QVBoxLayout;
class TrapShackFanClient;
class TrapShackToggle;
class TrapShackWindow;
class FanRow;

class TrapShackFansPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackFansPage(TrapShackWindow* window);

    /*-----------------------------------------------------*\
    | Last known state, for Home (empty preset = no reply)  |
    \*-----------------------------------------------------*/
    void                        PollOnce()          { onPoll(); }

    /*-----------------------------------------------------*\
    | For the new interface: the last status, why fans      |
    | aren't available (empty when they are), and commands  |
    \*-----------------------------------------------------*/
    QJsonObject                 LastStatus() const  { return(last_status); }
    void                        ReadSensors(bool restart);          /* every sensor; restart: lowest and highest start over */
    static QJsonObject          SampleSensors();                    /* for screenshots */
    void                        AskDay();                           /* the last 24 hours, kept by the fan engine */
    QString                     UnavailableTitle() const { return(app_unavailable_title); }
    QString                     UnavailableText() const  { return(app_unavailable_text); }
    QString                     UnavailableAction() const;
    void                        FixUnavailable();
    void                        SetPresetFromApp(const QString& key) { SendPreset(key); PollOnce(); }
    void                        SendFanFromApp(const QString& id, const QJsonObject& changes) { SendFan(id, changes); PollOnce(); }
    void                        SendCommand(const QJsonObject& command);
    void                        IdentifyFromApp(const QString& id) { Identify(id); }

    /*-----------------------------------------------------*\
    | For profiles: the fans as they are set now (empty     |
    | while TrapShack doesn't run them), and back to that   |
    | (false: it doesn't run them, so they were left alone) |
    \*-----------------------------------------------------*/
    QByteArray                  FansForProfile() const;
    bool                        RestoreFans(const QByteArray& kept);
    bool                        FansDiffer(const QByteArray& kept) const;    /* they were changed since */

signals:
    void                        StatusChanged();
    void                        SensorsRead(QVariantMap sensors);
    void                        DayArrived(QString readings);       /* the answer to AskDay(), as qt/TrapShackQml/Readings.js has them */

public:

    /*-----------------------------------------------------*\
    | Preset curves (temperature C, fan %), shared with the |
    | rows so a custom curve starts from the preset         |
    \*-----------------------------------------------------*/
    static QVector<QPointF>     PresetCurve(const QString& preset, const QString& source = QString("cpu"));

    void                        SendFan(const QString& id, const QJsonObject& changes);
    void                        Identify(const QString& id);
    QString                     CurrentPreset() const { return(preset); }

protected:
    void                        showEvent(QShowEvent* event) override;
    void                        hideEvent(QHideEvent* event) override;

private slots:
    void                        onPoll();
    void                        onReply(QJsonObject reply);
    void                        onUnreachable();
    void                        onCaughtUp(QJsonObject status);

private:
    QWidget*                    BuildModeCard();
    QWidget*                    BuildTemperatureCard();
    QWidget*                    BuildFansCard();

    void                        ShowUnavailable(const QString& title, const QString& text, const QString& action, int action_kind);
    void                        ShowContent();
    void                        RebuildRows(const QJsonArray& fans);
    void                        SendPreset(const QString& key);

    TrapShackWindow*            window;
    TrapShackFanClient*         client;
    QTimer                      poll_timer;
    int                         misses          = 0;
    QByteArray                  restoring;                      /* a profile's fans, until it is known how they are now */
    int                         catching_up     = 0;
    QString                     preset          = "balanced";
    bool                        enabled         = true;
    bool                        show_unused     = false;

    /*-----------------------------------------------------*\
    | Not available (no service, older service, no engine)  |
    \*-----------------------------------------------------*/
    QFrame*                     unavailable_card    = nullptr;
    QLabel*                     unavailable_title   = nullptr;
    QLabel*                     unavailable_text    = nullptr;
    QPushButton*                unavailable_action  = nullptr;
    int                         unavailable_kind    = 0;
    QString                     app_unavailable_action;

    QWidget*                    content             = nullptr;
    TrapShackToggle*            enable_toggle       = nullptr;
    TrapShackToggle*            sync_toggle         = nullptr;
    QButtonGroup*               preset_buttons      = nullptr;
    QLabel*                     mode_note           = nullptr;
    QLabel*                     cpu_value           = nullptr;
    QLabel*                     gpu_value           = nullptr;
    QWidget*                    cpu_gauge           = nullptr;
    QJsonObject                 last_status;
    QString                     app_unavailable_title;
    QString                     app_unavailable_text;
    QWidget*                    gpu_gauge           = nullptr;
    QLabel*                     cpu_name            = nullptr;
    QLabel*                     gpu_name            = nullptr;
    QFrame*                     hot_banner          = nullptr;
    QVBoxLayout*                rows_layout         = nullptr;
    QLabel*                     fans_hint           = nullptr;
    QLabel*                     fans_empty          = nullptr;
    QCheckBox*                  unused_check        = nullptr;
    QMap<QString, FanRow*>      rows;
    QStringList                 row_order;
    double                      cpu_temp            = -1.0;
    double                      gpu_temp            = -1.0;
};
