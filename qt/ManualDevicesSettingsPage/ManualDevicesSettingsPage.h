/*-----------------------------------------------------------------*\
| ManualDevicesSettingsPage.h                                       |
|                                                                   |
|   User interface for TrapShack RGB Manually Added Devices settings page |
|                                                                   |
|   This file is part of the TrapShack RGB project                  |
|   SPDX-License-Identifier: GPL-2.0-only                           |
\*-----------------------------------------------------------------*/

#pragma once

#include "BaseManualDeviceEntry.h"
#include "ManualDevicesTypeManager.h"
#include <nlohmann/json.hpp>
#include <map>
#include <QWidget>
#include <QLabel>
#include <QMenu>
#include <QListWidgetItem>

using json = nlohmann::json;

namespace Ui
{
    class ManualDevicesSettingsPage;
}

class ManualDevicesSettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit ManualDevicesSettingsPage(QWidget *parent = nullptr);
    ~ManualDevicesSettingsPage();

    bool saveIfChanged(); // For leaving the page: keeps what was changed, but no added entry that was never filled in. True if anything was saved

protected:
    bool eventFilter(QObject* watched, QEvent* event) override; // An entry grew (the app's style is applied once it shows): its row follows

public slots:
    void reloadList();
    void reloadMenu();

private slots:
    void onTextEditChanged(); // Slot connected to all text edits in all entries; for validation & marking dirty changes
    void onAddDeviceItemSelected(QAction* action);

    void changeEvent(QEvent *event);

    void on_removeDeviceButton_clicked();
    void on_deviceList_itemSelectionChanged();
    void on_ActionSaveNoRescan_triggered();
    void on_ActionSaveAndRescan_triggered();

private:
    Ui::ManualDevicesSettingsPage*        ui;
    std::vector<BaseManualDeviceEntry*>   entries;
    QMenu*                                addDeviceMenu;
    bool                                  unsavedChanges;
    QLabel*                               emptyHint;
    json                                  savedResult = json::object(); // What the settings hold
    std::map<BaseManualDeviceEntry*, json> blankEntries; // Entries added here, as they came

    QListWidgetItem* addEntry(BaseManualDeviceEntry* entry);
    void addEntries(const ManualDeviceTypeBlock&);
    void removeEntry(int row);
    void reloadEntries(const std::string& typeName);
    void clearList();
    json collectSettings(bool withBlanks);
    void storeSettings(const json& result);
    void saveSettings();
    void setUnsavedChanges(bool v);
    bool checkValidToSave();
};
