/*---------------------------------------------------------*\
| TrapShackDevicesPage.h                                    |
|                                                           |
|   Every detected device as a card.  Opening one shows the |
|   full per-device controls (modes, zones, single LEDs).   |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QVector>
#include <QWidget>
#include <functional>
#include <vector>

#include "RGBController.h"

class QGridLayout;
class QLabel;
class QProgressBar;
class QFrame;
class QTimer;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;
class TrapShackWindow;
class TrapShackDeviceCard;
class TrapShackRGBDevicePage;
class TrapShackDeviceView;

class TrapShackDevicesPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackDevicesPage(TrapShackWindow* window);

    /*-----------------------------------------------------*\
    | Opens the n-th device's page (smoke test)             |
    \*-----------------------------------------------------*/
    bool                            OpenDeviceAt(int index);

    /*-----------------------------------------------------*\
    | Things currently affecting the lights (for the banner) |
    \*-----------------------------------------------------*/
    struct Notice
    {
        QString                     text;
        QString                     action;             /* the button; "" for none */
        std::function<void()>       run;
    };

    const std::vector<Notice>&      Notices() const     { return(notices); }
    void                            RefreshNotices()    { UpdateNotice(); }
    void                            ShowList()              { CloseDevice(); }
    void                            ShowPairing();
    void                            ShowSmartLights();
    TrapShackDeviceView*            OpenView() const        { return(device_view); }
    RGBController*                  OpenController() const  { return(open_controller); }
    void                            ShowAdvancedFromApp()   { ShowAdvancedControls(); }

signals:
    void                            NoticesChanged();
    void                            BackToList();
    void                            DeviceOpened();

protected:
    bool                            eventFilter(QObject* watched, QEvent* event) override;
    void                            showEvent(QShowEvent* event) override;

private slots:
    void                            onDevicesChanged();
    void                            onDetectionStateChanged(bool running, int percent, QString text);

private:
    QWidget*                        BuildListView();
    QWidget*                        BuildDetailView();

    void                            RebuildCards();
    void                            RelayoutCards();
    void                            OpenDevice(RGBController* controller);
    void                            UpdateDetailTitle();
    void                            RenameDevice();
    void                            CloseDevice();
    void                            ShowDeviceInfo();
    void                            ShowAdvancedControls();
    void                            UpdateNotice();
    std::vector<Notice>             notices;
    std::string                     before_editor;      /* how the device was lit when its editor opened */

    TrapShackWindow*                window;
    QStackedWidget*                 views               = nullptr;

    /*-----------------------------------------------------*\
    | List view                                             |
    \*-----------------------------------------------------*/
    QLabel*                         count_label         = nullptr;
    QProgressBar*                   detection_bar       = nullptr;
    QLabel*                         detection_label     = nullptr;
    QWidget*                        cards_container     = nullptr;
    QGridLayout*                    cards_grid          = nullptr;
    QWidget*                        empty_state         = nullptr;
    QFrame*                         notice              = nullptr;
    QVBoxLayout*                    notice_layout       = nullptr;
    QString                         notice_signature;
    QPushButton*                    pair_button         = nullptr;
    QTimer*                         notice_timer        = nullptr;
    QVector<TrapShackDeviceCard*>   cards;
    QVector<RGBController*>         card_controllers;
    int                             card_columns        = 0;

    /*-----------------------------------------------------*\
    | Detail view                                           |
    \*-----------------------------------------------------*/
    QLabel*                         detail_title        = nullptr;
    QLabel*                         detail_subtitle     = nullptr;
    QVBoxLayout*                    detail_host         = nullptr;
    TrapShackDeviceView*            device_view         = nullptr;
    RGBController*                  open_controller     = nullptr;
};
