/*---------------------------------------------------------*\
| TrapShackSettingsPage.h                                   |
|                                                           |
|   Appearance, startup / background service, devices,      |
|   advanced tools and about                                |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QVector>
#include <QWidget>
#include <QStringList>
#include <vector>

class QLabel;
class QVBoxLayout;
class TrapShackWindow;
class TrapShackSwatch;
class TrapShackToggle;

class TrapShackSettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit TrapShackSettingsPage(TrapShackWindow* window);

    /*-----------------------------------------------------*\
    | Scrolls to "Other RGB apps" and refreshes it          |
    \*-----------------------------------------------------*/
    void                        ShowConflicts();

protected:
    void                        showEvent(QShowEvent* event) override;

private slots:
    void                        RefreshServiceRow();
    void                        RefreshAccentSwatches();
    void                        RefreshConflicts();

public:
    /* For the new Settings page */
    static QString              CollectDiagnosticsNow(const std::vector<class RGBController*>& controllers);
    void                        TurnOffServices(const QStringList& services);

private:
    void                        ShowSection(int index);
    class QStackedWidget*       sections            = nullptr;
    class QButtonGroup*         section_group       = nullptr;
    QWidget*                    BuildAppearanceCard();
    QWidget*                    BuildStartupCard();
    QWidget*                    BuildEffectsCard();
    QWidget*                    BuildConflictsCard();
    QWidget*                    BuildDevicesCard();
    QWidget*                    BuildAboutCard();

    QWidget*                    MakeSettingRow(const QString& title, const QString& description, QWidget* control);

    TrapShackWindow*            window;

    QVector<TrapShackSwatch*>   accent_swatches;

    TrapShackToggle*            service_toggle      = nullptr;
    QLabel*                     service_dot         = nullptr;
    QLabel*                     service_status      = nullptr;
    TrapShackToggle*            login_toggle        = nullptr;
    TrapShackToggle*            tray_toggle         = nullptr;
    TrapShackToggle*            sync_toggle         = nullptr;
    TrapShackToggle*            follow_toggle       = nullptr;
    QWidget*                    conflicts_card      = nullptr;
    QVBoxLayout*                conflicts_list      = nullptr;
};
