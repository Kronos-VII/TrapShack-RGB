/*---------------------------------------------------------*\
| TrapShackLightingPage.h                                   |
|                                                           |
|   One-click lighting: colour wheel, quick colours,        |
|   effects, brightness and speed for every device at once  |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QColor>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <QVector>
#include <QWidget>
#include <QPair>
#include <memory>
#include <QVector>

#include "TrapShackLighting.h"
#include "TrapShackSync.h"

class QBoxLayout;
class QButtonGroup;
class QFrame;
class QGridLayout;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSlider;
class TrapShackColorPicker;
class TrapShackWindow;
class TrapShackEffectTile;
class TrapShackSwatch;
class TrapShackFlowLayout;
class TrapShackGlowPreview;
class QHBoxLayout;

class TrapShackLightingPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackLightingPage(TrapShackWindow* window);

    /*-----------------------------------------------------*\
    | Used by the tray menu                                 |
    \*-----------------------------------------------------*/
    void                        ApplyQuickColor(const QColor& color);
    void                        ApplyEffectId(int effect_id);

    /*-----------------------------------------------------*\
    | Send the current look again (e.g. once it is known    |
    | the background service can't draw newer effects)      |
    \*-----------------------------------------------------*/
    void                        Reapply()           { QueueApply(true); }

    /*-----------------------------------------------------*\
    | Used by "Apply to all devices" on a device page       |
    \*-----------------------------------------------------*/
    void                        ApplyStaticToAll(const QColor& color);

    /*-----------------------------------------------------*\
    | The quick colours (name, colour), for the setup guide |
    \*-----------------------------------------------------*/
    static QVector<QPair<QString, QColor>> QuickColors();

    /*-----------------------------------------------------*\
    | Sync effects across all devices (Settings page)       |
    \*-----------------------------------------------------*/
    bool                        SyncEnabled() const { return(sync_enabled); }
    void                        SetSyncEnabled(bool enabled);

    /*-----------------------------------------------------*\
    | Draw effects a device can't do itself (Settings page) |
    \*-----------------------------------------------------*/
    bool                        FillInEnabled() const { return(fill_in_enabled); }
    void                        SetFillInEnabled(bool enabled);

    /*-----------------------------------------------------*\
    | Saved looks remember the effect so a synced effect    |
    | comes back with its profile                           |
    \*-----------------------------------------------------*/
    QVariantMap                 ExportLook() const;
    bool                        LookIsSynced(const QVariantMap& look) const;
    bool                        LookDiffers(const QVariantMap& look) const;
    void                        RestoreLook(const QVariantMap& look);
    void                        ApplyLook(const QVariantMap& look);   /* restore + send to devices */

    /*-----------------------------------------------------*\
    | Effect grid + speed, shown on the Effects page        |
    \*-----------------------------------------------------*/
    QWidget*                    EffectsPanel()      { return(effects_panel); }
    void                        DropPending();
    void                        ReleaseSync();

    /*-----------------------------------------------------*\
    | The current look, for Home and the Now playing bar    |
    \*-----------------------------------------------------*/
    int                         CurrentEffect() const   { return(state.effect); }
    QColor                      CurrentColor() const;
    int                         CurrentBrightness() const { return(state.brightness); }
    int                         CurrentSpeed() const    { return(state.speed); }
    QString                     LookTitle() const       { return(look_title); }
    bool                        IsOn() const;
    void                        SetBrightness(int value);
    void                        Power()                 { TogglePower(); }
    void                        SetSpeed(int value);
    bool                        Reverse() const         { return(state.reverse); }
    void                        SetReverse(bool reverse);
    /*-----------------------------------------------------*\
    | The color an effect in your color runs to, instead of |
    | to dark. It is kept while that is switched off        |
    \*-----------------------------------------------------*/
    bool                        TwoColors() const       { return(state.two_colors); }
    QColor                      SecondColor() const;
    void                        SetTwoColors(bool on);
    void                        SetSecondColor(const QColor& color, bool settled);
    void                        SwapColors();

    /*-----------------------------------------------------*\
    | Back to the lighting before the last change. Which    |
    | devices follow, and their own colors, stay as they    |
    | are, and so does turning the lights off               |
    \*-----------------------------------------------------*/
    bool                        CanUndo() const;
    void                        Undo();

    /* An effect with its colors in words: Wave, Red & Blue. A transparent second is none */
    static QString              Named(int effect, const QColor& color, const QColor& second);

    /*-----------------------------------------------------*\
    | For the new Colour page                               |
    \*-----------------------------------------------------*/
    void                        PickColorLive(const QColor& color)  { onWheelColorChanged(color); }
    QStringList                 RecentColors() const;
    /*-----------------------------------------------------*\
    | Blinks a device white for a few seconds, then puts it |
    | back. Anything else that is done to the lights ends   |
    | it at once                                            |
    \*-----------------------------------------------------*/
    void                        Find(RGBController* controller);
    void                        StopFinding();
    RGBController*              Finding() const         { return(found); }
    bool                        DeviceIncluded(const QString& key) const { return(!excluded_devices.contains(key)); }
    void                        SetDeviceIncluded(const QString& key, bool included);
    /*-----------------------------------------------------*\
    | For a device that is about to get colors of its own:  |
    | the main look leaves it alone from here on. True when |
    | it was dark with the rest, and is lit again as it was |
    \*-----------------------------------------------------*/
    bool                        TakeOwn(RGBController* controller);

signals:
    void                        LookChanged();
    void                        TargetsChanged();
    void                        FindingChanged();

public:

protected:
    bool                        eventFilter(QObject* watched, QEvent* event) override;
    void                        resizeEvent(QResizeEvent* event) override;

private slots:
    void                        onWheelColorChanged(const QColor& color);
    void                        onHexEdited();
    void                        onSwatchClicked();
    void                        onEffectClicked();
    void                        onBrightnessChanged(int value);
    void                        onSpeedChanged(int value);
    void                        onLiveTimer();
    void                        onFinalTimer();
    void                        onFindTimer();
    void                        onDevicesChanged();
    void                        onDetectionStateChanged(bool running, int percent, QString text);
    void                        onBootLightingSaved();

private:
    QWidget*                    BuildHeroCard();
    QWidget*                    BuildColorCard();
    QWidget*                    BuildEffectGroup(int group, const QString& title, const QString& note);
    QWidget*                    BuildSpeedCard();
    QWidget*                    BuildDevicesCard();

    void                        TogglePower();

    void                        LoadState();
    void                        SaveState();
    QVariantMap                 MainLook() const;
    void                        NoteLook();
    void                        UpdateHero();

    void                        SetColor(const QColor& color, bool from_wheel);
    void                        SelectEffect(int effect_id);
    void                        UpdateAdjustAvailability();
    void                        UpdateSupportNotes();
    void                        RelayoutEffectGrid(int group_index);
    void                        RebuildDeviceChips();

    void                        QueueApply(bool immediate);
    void                        ApplyNow(TrapShackLighting::ApplyPhase phase);
    void                        ApplyToController(RGBController* controller, TrapShackLighting::ApplyPhase phase);
    void                        LightOwn(RGBController* controller, const QString& key);
    void                        PushSyncConfig(bool save);
    TrapShackSync::Config       CurrentSyncConfig() const;

    TrapShackWindow*            window;
    TrapShackLightingState      state;
    QSet<QString>               excluded_devices;
    QVariantMap                 own_looks;      /* of devices with their own colors, while the lights are off */
    bool                        sync_enabled        = false;
    bool                        fill_in_enabled     = true;
    int                         last_on_effect      = EFFECT_STATIC;
    QVariantMap                 noted;          /* the look as it last settled */
    QList<QVariantMap>          undo;           /* and those before it, the newest last */

    /*-----------------------------------------------------*\
    | Widgets                                               |
    \*-----------------------------------------------------*/
    QBoxLayout*                 color_layout        = nullptr;
    TrapShackColorPicker*       wheel               = nullptr;
    QLineEdit*                  hex_edit            = nullptr;
    TrapShackSwatch*            current_swatch      = nullptr;
    QVector<TrapShackSwatch*>   swatches;
    QWidget*                    recent_host         = nullptr;
    QHBoxLayout*                recent_layout       = nullptr;
    void                        RefreshRecent();
    struct EffectGroup
    {
        QWidget*                        container   = nullptr;
        QGridLayout*                    grid        = nullptr;
        QVector<TrapShackEffectTile*>   tiles;
        int                             columns     = 0;
    };

    QVector<EffectGroup>        effect_groups;
    QVector<TrapShackEffectTile*> effect_tiles;
    QButtonGroup*               effect_buttons      = nullptr;
    QSlider*                    brightness_slider   = nullptr;
    QString                     look_title;
    QSlider*                    speed_slider        = nullptr;
    QLabel*                     brightness_value    = nullptr;
    QLabel*                     speed_value         = nullptr;
    QLabel*                     speed_label         = nullptr;
    QLabel*                     saved_label         = nullptr;
    TrapShackGlowPreview*       hero                = nullptr;
    QLabel*                     hero_title          = nullptr;
    QLabel*                     hero_detail         = nullptr;
    QPushButton*                power_button        = nullptr;
    QWidget*                    effects_panel       = nullptr;
    QLabel*                     devices_hint        = nullptr;
    QLabel*                     empty_label         = nullptr;
    QProgressBar*               detection_bar       = nullptr;
    QWidget*                    chips_container     = nullptr;
    TrapShackFlowLayout*        chips_layout        = nullptr;

    /*-----------------------------------------------------*\
    | Apply throttling: live updates at most ~20 per second |
    | while dragging, then one full apply when you stop     |
    \*-----------------------------------------------------*/
    QTimer                      live_timer;
    QTimer                      final_timer;

    /*-----------------------------------------------------*\
    | The device that blinks, and how far it is             |
    \*-----------------------------------------------------*/
    QTimer                      find_timer;
    std::unique_ptr<TrapShackBlink> blink;
    RGBController*              found               = nullptr;
    std::string                 found_key;          /* kept here: the device may be unplugged meanwhile */
    int                         find_step           = 0;
};
