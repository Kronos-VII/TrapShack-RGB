/*---------------------------------------------------------*\
| ManualDevicesSettingsPage.cpp                             |
|                                                           |
|   User interface for TrapShack RGB Manually Added Devices |
|   settings page                                           |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <thread>
#include "ManualDevicesSettingsPage.h"
#include "ui_ManualDevicesSettingsPage.h"

#include "NanoleafSettingsEntry.h"
#include "ResourceManager.h"
#include "SettingsManager.h"

#include <QLineEdit>
#include <QVBoxLayout>

static void ManualDevicesPageResourceManagerCallback(void* this_ptr, unsigned int update_reason)
{
    ManualDevicesSettingsPage * this_obj = (ManualDevicesSettingsPage *)this_ptr;

    switch(update_reason)
    {
        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE:
            QMetaObject::invokeMethod(this_obj, "reloadList", Qt::QueuedConnection);
            break;
    }
}

ManualDevicesSettingsPage::ManualDevicesSettingsPage(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::ManualDevicesSettingsPage)
{
    ui->setupUi(this);
    ResourceManager::get()->RegisterResourceManagerCallback(&ManualDevicesPageResourceManagerCallback, this);

    addDeviceMenu = new QMenu(this);
    ui->addDeviceButton->setMenu(addDeviceMenu);
    connect(addDeviceMenu, &QMenu::triggered, this, &ManualDevicesSettingsPage::onAddDeviceItemSelected);

    QMenu* saveButtonMenu = new QMenu(this);
    saveButtonMenu->addAction(ui->ActionSaveAndRescan);
    saveButtonMenu->addAction(ui->ActionSaveNoRescan);
    ui->saveConfigurationButton->setMenu(saveButtonMenu);
    ui->saveConfigurationButton->setDefaultAction(ui->ActionSaveAndRescan);

    emptyHint = new QLabel(tr("Nothing added yet. Choose Add Device to add a light or controller."), ui->deviceList->viewport());
    emptyHint->setObjectName("Hint");
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->setWordWrap(true);
    (new QVBoxLayout(ui->deviceList->viewport()))->addWidget(emptyHint);

    reloadList();
}

ManualDevicesSettingsPage::~ManualDevicesSettingsPage()
{
    ResourceManager::get()->UnregisterResourceManagerCallback(&ManualDevicesPageResourceManagerCallback, this);
    clearList();
    delete ui;
}

bool ManualDevicesSettingsPage::eventFilter(QObject* watched, QEvent* event)
{
    if(event->type() == QEvent::LayoutRequest)
    {
        for(std::size_t i = 0; i < entries.size(); i++)
        {
            if(entries[i] == watched)
            {
                ui->deviceList->item((int)i)->setSizeHint(entries[i]->sizeHint());
            }
        }
    }

    return QWidget::eventFilter(watched, event);
}

void ManualDevicesSettingsPage::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
        reloadMenu();
    }
}

void ManualDevicesSettingsPage::on_removeDeviceButton_clicked()
{
    int cur_row = ui->deviceList->currentRow();

    if(cur_row < 0)
    {
        return;
    }

    removeEntry(cur_row);
    setUnsavedChanges(true);
}

void ManualDevicesSettingsPage::removeEntry(int row)
{
    QListWidgetItem* item = ui->deviceList->takeItem(row);

    ui->deviceList->removeItemWidget(item);
    delete item;

    BaseManualDeviceEntry* entry = entries[row];
    entries.erase(entries.begin() + row);
    blankEntries.erase(entry);
    delete entry;
}

/*---------------------------------------------------------*\
| The Nanoleaf window saves by itself. What was removed     |
| from the list and not saved yet stays removed, unless it  |
| was paired again                                          |
\*---------------------------------------------------------*/
void ManualDevicesSettingsPage::reloadNanoleaf()
{
    const auto devices = [](const json& all) { return all.value("NanoleafDevices", json::object()).value("devices", json::object()); };
    const json saved   = devices(savedResult);
    const json listed  = devices(collectSettings(true));

    for(int row = (int)entries.size() - 1; row >= 0; row--)
    {
        if(entries[row]->getSettingsSection() == "NanoleafDevices")
        {
            removeEntry(row);
        }
    }

    for(const ManualDeviceTypeBlock& block : ManualDevicesTypeManager::get()->getRegisteredTypes())
    {
        if(block.settingsSection == "NanoleafDevices")
        {
            addEntries(block);
        }
    }

    for(int row = (int)entries.size() - 1; row >= 0; row--)
    {
        NanoleafSettingsEntry* entry = dynamic_cast<NanoleafSettingsEntry*>(entries[row]);

        if(entry && !listed.contains(entry->getLocation()) && saved.value(entry->getLocation(), json()) == entry->saveSettings())
        {
            removeEntry(row);
        }
    }

    setUnsavedChanges(true);
}

json ManualDevicesSettingsPage::collectSettings(bool withBlanks)
{
    json result = json::object();

    /*-----------------------------------------------------------------------------*\
    | First, cache the data that will be stored as JSON                             |
    | We wrap data into arrays by type (except Nanoleaf)                            |
    | Nanoleaf stores it's data as an object with "location" as key for some reason |
    \*-----------------------------------------------------------------------------*/
    for(std::size_t idx = 0; idx < entries.size(); idx++)
    {
        std::map<BaseManualDeviceEntry*, json>::const_iterator blank = blankEntries.find(entries[idx]);
        if(!withBlanks && blank != blankEntries.end() && (blank->second == entries[idx]->saveSettings() || !entries[idx]->isDataValid()))
        {
            continue;
        }

        std::string section = entries[idx]->getSettingsSection();
        if(section == "NanoleafDevices")
        {
            NanoleafSettingsEntry* entry = dynamic_cast<NanoleafSettingsEntry*>(entries[idx]);
            result[section]["devices"][entry->getLocation()] = entries[idx]->saveSettings();
        }
        else if(section == "PhilipsHueDevices")
        {
            result[section]["bridges"].push_back(entries[idx]->saveSettings());
        }
        else
        {
            result[section]["devices"].push_back(entries[idx]->saveSettings());
        }
    }

    return result;
}

void ManualDevicesSettingsPage::saveSettings()
{
    storeSettings(collectSettings(true));
}

bool ManualDevicesSettingsPage::saveIfChanged()
{
    json result = collectSettings(false);

    if(result == savedResult)
    {
        return false;
    }

    storeSettings(result);
    return true;
}

void ManualDevicesSettingsPage::storeSettings(const json& result)
{
    SettingsManager* sm = ResourceManager::get()->GetSettingsManager();

    /*---------------------------------------------------------*\
    | Transfer data from the cached object into config sections |
    | Only the kinds that were changed here: a pairing or the   |
    | Nanoleaf window may have saved to the others meanwhile.   |
    | Use ALL possible settings entry names, so that those with |
    | all entries deleted are cleared properly                  |
    \*---------------------------------------------------------*/
    std::vector<ManualDeviceTypeBlock> blocks = ManualDevicesTypeManager::get()->getRegisteredTypes();
    for(std::size_t i = 0; i < blocks.size(); i++)
    {
        json section = result.value(blocks[i].settingsSection, json::object());

        if(section != savedResult.value(blocks[i].settingsSection, json::object()))
        {
            sm->SetSettings(blocks[i].settingsSection, section);
        }
    }
    sm->SaveSettings();

    savedResult = result;

    setUnsavedChanges(false);
}

void ManualDevicesSettingsPage::reloadMenu()
{
    std::vector<std::string> names = ManualDevicesTypeManager::get()->getRegisteredTypeNames();

    addDeviceMenu->clear();
    for(std::size_t i = 0; i < names.size(); i++)
    {
        QAction* action = addDeviceMenu->addAction(qApp->translate("ManualDevice", names[i].c_str()));
        action->setData(QString::fromStdString(names[i]));
    }
}

void ManualDevicesSettingsPage::reloadList()
{
    /*---------------------------------------------------------*\
    | A scan that ends while something is being typed in here   |
    | must not wipe it                                          |
    \*---------------------------------------------------------*/
    if(collectSettings(true) != savedResult)
    {
        return;
    }

    clearList();
    addDeviceMenu->clear();

    std::vector<ManualDeviceTypeBlock> blocks = ManualDevicesTypeManager::get()->getRegisteredTypes();
    for(std::size_t i = 0; i < blocks.size(); i++)
    {
        addEntries(blocks[i]);

        /*------------------------------------------------------------*\
        | While we have all the data at hand, load in the menu as well |
        \*------------------------------------------------------------*/
        QAction* action = addDeviceMenu->addAction(qApp->translate("ManualDevice", blocks[i].name.c_str()));
        action->setData(QString::fromStdString(blocks[i].name));
    }

    /*---------------------------------------------------------*\
    | Refresh button state                                      |
    \*---------------------------------------------------------*/
    savedResult = collectSettings(true);
    setUnsavedChanges(false);
    on_deviceList_itemSelectionChanged();
}

void ManualDevicesSettingsPage::onTextEditChanged()
{
    setUnsavedChanges(true);
}

void ManualDevicesSettingsPage::clearList()
{
    std::vector<BaseManualDeviceEntry*> entries_copy;
    entries_copy.swap(entries);
    blankEntries.clear();
    ui->deviceList->clear();

    for(std::size_t i = 0; i < entries_copy.size(); i++)
    {
        delete entries_copy[i];
    }

    entries_copy.clear();
    setUnsavedChanges(true);
}

void ManualDevicesSettingsPage::setUnsavedChanges(bool v)
{
    unsavedChanges = v;
    emptyHint->setVisible(entries.empty());

    if(v)
    {
        ui->saveConfigurationButton->setStyleSheet("font: bold");
    }
    else
    {
        ui->saveConfigurationButton->setStyleSheet("");
    }
}

bool ManualDevicesSettingsPage::checkValidToSave()
{
    for(std::size_t i = 0; i < entries.size(); i++)
    {
        if(!entries[i]->isDataValid())
        {
            return false;
        }
    }

    return true;
}

QListWidgetItem* ManualDevicesSettingsPage::addEntry(BaseManualDeviceEntry* entry)
{
	if(!entry)
	{
        return nullptr;
	}

    /*---------------------------------------------------------*\
    | Find EVERY QLineEdit in the entry and get notified if ANY |
    | text in them changes - for validation                     |
    | Validation mostly affects the "Save" button state         |
    \*---------------------------------------------------------*/
    QList<QLineEdit*> textEditList = entry->findChildren<QLineEdit*>(QString(), Qt::FindChildrenRecursively);
    for(qsizetype i = 0; i < textEditList.size(); i++)
    {
        connect(textEditList[i], &QLineEdit::textChanged, this, &ManualDevicesSettingsPage::onTextEditChanged);
    }

    QListWidgetItem* item = new QListWidgetItem;

    item->setSizeHint(entry->sizeHint());

    entry->installEventFilter(this);

    ui->deviceList->addItem(item);
    ui->deviceList->setItemWidget(item, entry);
    ui->deviceList->show();

    entries.push_back(entry);

    /*---------------------------------------------------------*\
    | New entries generally indicate unsaved changes            |
    \*---------------------------------------------------------*/
    setUnsavedChanges(true);

    return item;
}

void ManualDevicesSettingsPage::addEntries(const ManualDeviceTypeBlock& block)
{
    /*---------------------------------------------------------*\
    | Spawn list entries for all config entries of one type     |
    \*---------------------------------------------------------*/
    json settings = ResourceManager::get()->GetSettingsManager()->GetSettings(block.settingsSection);
    const char* array_name = "devices";
    if(block.settingsSection == "PhilipsHueDevices")
    {
        array_name = "bridges";
    }

    if(settings.contains(array_name))
    {
        json& array_ref = settings[array_name];

        if(!array_ref.is_array() && !array_ref.is_object())
        {
            return;
        }
        /*-----------------------------------------------------------------*\
        | Nanoleaf stores it's data as objects with location field as "key" |
        | everything else is arrays                                         |
        | For uniformity, use iterators, as if it's always an object        |
        \*-----------------------------------------------------------------*/
        for(json::const_iterator iter = array_ref.begin(); iter != array_ref.end(); ++iter)
        {
            if(!iter.value().empty())
            {
                BaseManualDeviceEntry* entry = block.spawn(iter.value());

                /*---------------------------------------------------*\
                | Note: spawn functions are allowed to return nullptr |
                \*---------------------------------------------------*/
                if(entry)
                {
                    addEntry(entry);
                }
            }
        }
    }
}

void ManualDevicesSettingsPage::onAddDeviceItemSelected(QAction* action)
{
    /*---------------------------------------------------------*\
    | Spawn new entry based on name                             |
    \*---------------------------------------------------------*/
    std::string             entryName   = action->data().toString().toStdString();
    BaseManualDeviceEntry*  entry       = ManualDevicesTypeManager::get()->spawnByTypeName(entryName, json());

    /*---------------------------------------------------------*\
    | Note: spawn functions are allowed to return nullptr       |
    \*---------------------------------------------------------*/
    if(entry)
    {
        blankEntries[entry] = entry->saveSettings();

        QListWidgetItem* item = addEntry(entry);

        /*-----------------------------------------------------*\
        | Scroll to the newly added entry (last one in the list |
        \*-----------------------------------------------------*/
        if(item)
        {
            ui->deviceList->scrollToItem(item);
        }
    }
    else
    {
        /*-----------------------------------------------------*\
        | Nanoleaf has a window of its own, which saved already  |
        \*-----------------------------------------------------*/
        reloadNanoleaf();
    }
}

void ManualDevicesSettingsPage::on_deviceList_itemSelectionChanged()
{
    /*---------------------------------------------------------*\
    | Enable Remove button if any entry is selected             |
    \*---------------------------------------------------------*/
    int     cur_row     = ui->deviceList->currentRow();
    bool    anySelected = (cur_row >= 0);

    ui->removeDeviceButton->setEnabled(anySelected);
}

void ManualDevicesSettingsPage::on_ActionSaveNoRescan_triggered()
{
    saveSettings();
}

void ManualDevicesSettingsPage::on_ActionSaveAndRescan_triggered()
{
    saveSettings();

    /*-----------------------------------------------------*\
    | Run RescanDevices in an asynchronous thread to avoid  |
    | locking the UI thread                                 |
    \*-----------------------------------------------------*/
    std::thread rescan_thread([](){ResourceManager::get()->RescanDevices();});
    rescan_thread.detach();
}

