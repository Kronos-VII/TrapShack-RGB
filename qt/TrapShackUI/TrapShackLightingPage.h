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

#include "TrapShackLighting.h"

class QBoxLayout;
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
    | Used by "Apply to all devices" on a device page       |
    \*-----------------------------------------------------*/
    void                        ApplyStaticToAll(const QColor& color);

    /*-----------------------------------------------------*\
    | Sync effects across all devices (Settings page)       |
    \*-----------------------------------------------------*/
    bool                        SyncEnabled() const { return(sync_enabled); }
    void                        SetSyncEnabled(bool enabled);

    /*-----------------------------------------------------*\
    | Saved looks remember the effect so a synced effect    |
    | comes back with its profile                           |
    \*-----------------------------------------------------*/
    QVariantMap                 ExportLook() const;
    bool                        LookIsSynced(const QVariantMap& look) const;
    void                        RestoreLook(const QVariantMap& look);
    void                        ApplyLook(const QVariantMap& look);   /* restore + send to devices */

    /*-----------------------------------------------------*\
    | Effect grid + speed, shown on the Effects page        |
    \*-----------------------------------------------------*/
    QWidget*                    EffectsPanel()      { return(effects_panel); }
    void                        ReleaseSync();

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
    void                        onDevicesChanged();
    void                        onDetectionStateChanged(bool running, int percent, QString text);
    void                        onBootLightingSaved();

private:
    QWidget*                    BuildColorCard();
    QWidget*                    BuildEffectCard();
    QWidget*                    BuildCurrentEffectCard();
    QWidget*                    BuildBrightnessCard();
    QWidget*                    BuildSpeedCard();
    QWidget*                    BuildDevicesCard();

    void                        LoadState();
    void                        SaveState();
    void                        UpdateHero();

    void                        SetColor(const QColor& color, bool from_wheel);
    void                        SelectEffect(int effect_id);
    void                        UpdateAdjustAvailability();
    void                        UpdateSupportNotes();
    void                        RelayoutEffectGrid();
    void                        RebuildDeviceChips();

    void                        QueueApply(bool immediate);
    void                        ApplyNow(TrapShackLighting::ApplyPhase phase);
    void                        ApplyToController(RGBController* controller, TrapShackLighting::ApplyPhase phase);
    void                        PushSyncConfig(bool save);

    TrapShackWindow*            window;
    TrapShackLightingState      state;
    QSet<QString>               excluded_devices;
    bool                        sync_enabled        = false;

    /*-----------------------------------------------------*\
    | Widgets                                               |
    \*-----------------------------------------------------*/
    QBoxLayout*                 columns_layout      = nullptr;
    TrapShackColorPicker*       wheel               = nullptr;
    QLineEdit*                  hex_edit            = nullptr;
    TrapShackSwatch*            current_swatch      = nullptr;
    QVector<TrapShackSwatch*>   swatches;
    QWidget*                    effect_container    = nullptr;
    QGridLayout*                effect_grid         = nullptr;
    QVector<TrapShackEffectTile*> effect_tiles;
    QSlider*                    brightness_slider   = nullptr;
    QSlider*                    speed_slider        = nullptr;
    QLabel*                     brightness_value    = nullptr;
    QLabel*                     speed_value         = nullptr;
    QLabel*                     speed_label         = nullptr;
    QLabel*                     saved_label         = nullptr;
    TrapShackGlowPreview*       hero                = nullptr;
    TrapShackGlowPreview*       effects_hero        = nullptr;
    QWidget*                    effects_panel       = nullptr;
    QLabel*                     current_effect_label = nullptr;
    QLabel*                     current_effect_note = nullptr;
    QLabel*                     devices_hint        = nullptr;
    QLabel*                     empty_label         = nullptr;
    QProgressBar*               detection_bar       = nullptr;
    QWidget*                    chips_container     = nullptr;
    TrapShackFlowLayout*        chips_layout        = nullptr;
    int                         effect_columns      = 0;

    /*-----------------------------------------------------*\
    | Apply throttling: live updates at most ~20 per second |
    | while dragging, then one full apply when you stop     |
    \*-----------------------------------------------------*/
    QTimer                      live_timer;
    QTimer                      final_timer;
};
