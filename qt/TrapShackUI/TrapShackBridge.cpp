/*---------------------------------------------------------*\
| TrapShackBridge.cpp                                       |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackBridge.h"
#include "TrapShackGlowPreview.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QDateTime>
#include <QUrl>
#include <QDesktopServices>
#include "TrapShackConflicts.h"
#include "TrapShackDiagnostics.h"
#include "TrapShackScreens.h"
#include "TrapShackWindow.h"
#include "TrapShackLightingPage.h"
#include "TrapShackFansPage.h"
#include "TrapShackDevicesPage.h"
#include "TrapShackDeviceView.h"
#include "TrapShackProfilesPage.h"
#include "TrapShackLighting.h"
#include "TrapShackNames.h"
#include "TrapShackPeripherals.h"
#include "TrapShackTheme.h"

#include <algorithm>
#include "TrapShackSmokeTest.h"
#include "TrapShackUpdater.h"
#include "RGBController.h"

#include <QJsonArray>
#include <QSettings>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QJsonObject>

TrapShackBridge::TrapShackBridge(TrapShackWindow* parent_window) : QObject(parent_window)
{
    window = parent_window;

    connect(window->LightingPage(), &TrapShackLightingPage::LookChanged, this, &TrapShackBridge::lookChanged);
    connect(TrapShackTheme::Get(),  &TrapShackTheme::AccentChanged,      this, [this](const QColor&) { emit lookChanged(); });
    connect(window,                 &TrapShackWindow::DevicesChanged,    this, &TrapShackBridge::devicesChanged);
    connect(window,                 &TrapShackWindow::ServiceStateChanged, this, &TrapShackBridge::statusChanged);
    connect(window,                 &TrapShackWindow::UpdateStateChanged,  this, &TrapShackBridge::statusChanged);
    connect(window->LightingPage(), &TrapShackLightingPage::TargetsChanged, this, &TrapShackBridge::targetsChanged);
    connect(window,                 &TrapShackWindow::DevicesChanged,    this, &TrapShackBridge::targetsChanged);
    connect(window,                 &TrapShackWindow::ProfilesChanged,   this, &TrapShackBridge::profilesChanged);
    connect(window,                 &TrapShackWindow::ProfilesChanged,   this, &TrapShackBridge::lookChanged);
    connect(window,                 &TrapShackWindow::FrameStateChanged, this, &TrapShackBridge::frameChanged);
    connect(window->DevicesPage(), &TrapShackDevicesPage::DeviceOpened, this, [this]()
    {
        if(TrapShackDeviceView* view = window->DevicesPage()->OpenView())
        {
            connect(view, &TrapShackDeviceView::AppStateChanged, this, &TrapShackBridge::deviceChanged);
        }
        emit deviceChanged();
    });
    connect(window, &TrapShackWindow::DevicesChanged, this, &TrapShackBridge::deviceChanged);
    connect(window, &TrapShackWindow::ServiceStateChanged, this, &TrapShackBridge::settingsChanged);
    connect(window, &TrapShackWindow::DevicesChanged, this, [this]() { conflicts_valid = false; emit conflictsChanged(); });
    connect(window, &TrapShackWindow::DetectionStateChanged, this, [this](bool running, int, QString)
    {
        if(!running && rescan_again)
        {
            rescan_again = false;
            rescan();
            return;
        }
        if(!running)
        {
            emit peripheralsChanged();
        }
        if(!running && rescan_toast)
        {
            rescan_toast = false;
            emit devicesChanged();
            int count = (int)window->Controllers().size();
            emit toast(count == 1 ? QString("Found 1 device") : QString("Found %1 devices").arg(count));
        }
    });
    connect(window, &TrapShackWindow::UpdateStateChanged,  this, &TrapShackBridge::settingsChanged);
    connect(TrapShackTheme::Get(), &TrapShackTheme::AccentChanged, this, &TrapShackBridge::settingsChanged);
    connect(window->FansPage(),     &TrapShackFansPage::StatusChanged,   this, &TrapShackBridge::fansChanged);
}

/*---------------------------------------------------------*\
| Look                                                      |
\*---------------------------------------------------------*/
QColor TrapShackBridge::Accent() const
{
    return(TrapShackTheme::Get()->Accent());
}

QColor TrapShackBridge::Glow() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    const TrapShackEffect&  effect = TrapShackLighting::Effect(page->CurrentEffect());
    QColor                  glow;

    if(!page->IsOn())                 glow = QColor(90, 90, 110, 110);
    else if(effect.uses_color)        glow = page->CurrentColor();
    else if(effect.has_scene_color)   glow = QColor(RGBGetRValue(effect.scene_color), RGBGetGValue(effect.scene_color), RGBGetBValue(effect.scene_color));
    else                              glow = Accent();

    if(glow.value() < 40)
    {
        glow = QColor(90, 90, 110, 110);
    }

    return(glow);
}

int     TrapShackBridge::Effect() const     { return(window->LightingPage()->CurrentEffect()); }
QColor  TrapShackBridge::Color() const      { return(window->LightingPage()->CurrentColor()); }
int     TrapShackBridge::Brightness() const { return(window->LightingPage()->CurrentBrightness()); }
int     TrapShackBridge::Speed() const      { return(window->LightingPage()->CurrentSpeed()); }
bool    TrapShackBridge::IsOn() const       { return(window->LightingPage()->IsOn()); }
QString TrapShackBridge::LookTitle() const  { return(window->LightingPage()->LookTitle()); }
QString TrapShackBridge::LookDetail() const { return(window->LightingPage()->LookDetail()); }

QString TrapShackBridge::EffectName() const
{
    return(QString::fromStdString(TrapShackLighting::Effect(Effect()).name));
}

bool TrapShackBridge::UsesColor() const { return(TrapShackLighting::Effect(Effect()).uses_color); }
bool TrapShackBridge::UsesSpeed() const { return(TrapShackLighting::Effect(Effect()).uses_speed); }

QVariantList TrapShackBridge::Effects() const
{
    QVariantList list;

    for(const TrapShackEffect& effect : TrapShackLighting::Effects())
    {
        if(effect.group == EFFECT_GROUP_NONE)
        {
            continue;
        }

        QVariantMap item;
        item["id"]          = effect.id;
        item["name"]        = QString::fromStdString(effect.name);
        item["description"] = QString::fromStdString(effect.description);
        item["scene"]       = (effect.group == EFFECT_GROUP_SCENE) || !effect.uses_color;
        list.append(item);
    }

    return(list);
}

QVariantList TrapShackBridge::QuickColors() const
{
    QVariantList list;

    for(const QPair<QString, QColor>& pick : TrapShackLightingPage::QuickColors())
    {
        QVariantMap item;
        item["name"]  = pick.first;
        item["color"] = pick.second;
        list.append(item);
    }

    return(list);
}

/*---------------------------------------------------------*\
| Devices                                                   |
\*---------------------------------------------------------*/
static QString DeviceKind(device_type type)
{
    switch(type)
    {
        case DEVICE_TYPE_MOTHERBOARD:   return("board");
        case DEVICE_TYPE_DRAM:          return("ram");
        case DEVICE_TYPE_GPU:           return("gpu");
        case DEVICE_TYPE_COOLER:        return("cooler");
        case DEVICE_TYPE_LEDSTRIP:      return("strip");
        case DEVICE_TYPE_KEYBOARD:
        case DEVICE_TYPE_KEYPAD:        return("keyboard");
        case DEVICE_TYPE_MOUSE:         return("mouse");
        case DEVICE_TYPE_MOUSEMAT:      return("mousemat");
        case DEVICE_TYPE_HEADSET:
        case DEVICE_TYPE_HEADSET_STAND: return("headset");
        case DEVICE_TYPE_GAMEPAD:       return("gamepad");
        case DEVICE_TYPE_SPEAKER:       return("speaker");
        case DEVICE_TYPE_MICROPHONE:    return("mic");
        case DEVICE_TYPE_CASE:          return("case");
        case DEVICE_TYPE_MONITOR:       return("monitor");
        case DEVICE_TYPE_LAPTOP:        return("laptop");
        case DEVICE_TYPE_LIGHT:         return("light");
        case DEVICE_TYPE_STORAGE:       return("storage");
        default:                        return("other");
    }
}

static QString KindLabel(const QString& kind)
{
    static const QMap<QString, QString> labels =
    {
        { "board", "Motherboard" }, { "ram", "Memory" }, { "gpu", "Graphics card" }, { "cooler", "Cooler" },
        { "strip", "Lighting" }, { "keyboard", "Keyboard" }, { "mouse", "Mouse" }, { "mousemat", "Mousepad" },
        { "headset", "Headset" }, { "gamepad", "Controller" }, { "speaker", "Speaker" }, { "mic", "Microphone" },
        { "case", "Case" }, { "monitor", "Monitor" }, { "laptop", "Laptop" }, { "light", "Light" }, { "storage", "Storage" }, { "keypad", "Keypad" }
    };
    return(labels.value(kind, "Device"));
}

QVariantList TrapShackBridge::Devices() const
{
    QVariantList list;
    int          index = 0;

    for(RGBController* controller : window->Controllers())
    {
        QString kind = DeviceKind(controller->GetDeviceType());

        QVariantMap item;
        item["index"]  = index++;
        item["name"]   = TrapShackNames::Name(controller);
        item["vendor"] = QString::fromStdString(controller->GetVendor());
        item["kind"]   = kind;
        item["type"]   = KindLabel(kind);
        item["leds"]   = (int)controller->GetLEDCount();
        list.append(item);
    }

    return(list);
}

int TrapShackBridge::DeviceCount() const
{
    return((int)window->Controllers().size());
}

/*---------------------------------------------------------*\
| Keyboards, mice and the like                              |
\*---------------------------------------------------------*/
static QString Brand(const QString& name)
{
    static const QStringList two_words = { "Attack Shark", "Cooler Master", "Dark Project", "Das Keyboard", "Raspberry Pi", "Red Square", "Turtle Beach" };

    for(const QString& brand : two_words)
    {
        if(name.startsWith(brand)) return(brand);
    }

    QString first = name.section(' ', 0, 0);
    return(first == "Asus" ? QString("ASUS") : first == "HID" ? QString("Other") : first);
}

QVariantList TrapShackBridge::Peripherals() const
{
    QVariantList list;

    for(const TrapShackPeripherals::Entry& entry : TrapShackPeripherals::List())
    {
        QString name = QString::fromStdString(entry.name);

        QVariantMap item;
        item["name"]  = name;
        item["brand"] = Brand(name);
        item["type"]  = KindLabel(QString::fromStdString(entry.kind));
        item["on"]    = entry.on;
        item["found"] = entry.found;
        list.append(item);
    }

    return(list);
}

void TrapShackBridge::setPeripheral(const QString& name, bool on)
{
    TrapShackPeripherals::Set(name.toStdString(), on);
    emit peripheralsChanged();

    /* A scan already under way may have passed it by */
    if(rescan_toast || window->IsDetecting())
    {
        rescan_again = true;
    }
    else
    {
        rescan();
    }
}

/*---------------------------------------------------------*\
| Fans                                                      |
\*---------------------------------------------------------*/
QVariantList TrapShackBridge::Fans() const
{
    QVariantList list;
    QJsonArray   fans = window->FansPage()->LastStatus().value("fans").toArray();

    for(const QJsonValue& value : fans)
    {
        QJsonObject fan = value.toObject();

        /* Headers with nothing plugged in */
        bool connected = fan.value("gpu").toBool() || !fan.value("has_rpm").toBool() || (fan.value("rpm").toDouble() > 0)
                      || fan.value("ever_spun").toBool(true);
        if(!connected)
        {
            continue;
        }

        QVariantMap item;
        item["id"]       = fan.value("id").toString();
        item["name"]     = fan.value("name").toString();
        item["autoName"] = fan.value("auto_name").toString();
        item["hardware"] = fan.value("hardware").toString();
        item["rpm"]      = fan.value("rpm").toDouble(-1);
        item["hasRpm"]   = fan.value("has_rpm").toBool(true);
        item["percent"]  = fan.value("percent").toDouble(-1);
        item["gpu"]      = fan.value("gpu").toBool();
        item["pump"]     = fan.value("pump").toBool();
        item["cardAuto"] = fan.value("card_auto").toBool();
        item["driven"]   = fan.value("software").toBool();
        item["mode"]     = fan.value("mode").toString();
        item["preset"]   = fan.value("preset").toString();
        item["ownSwitch"] = fan.value("own_switch").toBool();
        item["source"]   = fan.value("source").toString();
        item["fixed"]    = fan.value("fixed").toDouble(50);

        QVariantList curve;
        for(const QJsonValue& point : fan.value("curve").toArray())
        {
            QJsonArray pair = point.toArray();
            if(pair.size() == 2) curve.append(QVariantMap({ { "t", pair[0].toDouble() }, { "p", pair[1].toDouble() } }));
        }
        item["curve"]    = curve;
        list.append(item);
    }

    /*-----------------------------------------------------*\
    | In the order you put them in (new fans at the end)    |
    \*-----------------------------------------------------*/
    QStringList order = TrapShackTheme::Settings()->value("fans/order").toStringList();
    auto        place = [&order](const QVariant& fan)
    {
        int at = order.indexOf(fan.toMap().value("id").toString());
        return(at < 0 ? order.size() : at);
    };
    std::stable_sort(list.begin(), list.end(), [&place](const QVariant& a, const QVariant& b) { return(place(a) < place(b)); });

    return(list);
}

/*---------------------------------------------------------*\
| Move a fan one place up (-1) or down (+1) among its own   |
| kind: pumps with pumps, fans with fans                    |
\*---------------------------------------------------------*/
void TrapShackBridge::moveFan(const QString& id, int step)
{
    QVariantList fans = Fans();
    QStringList  order;
    int          from = -1;

    for(const QVariant& fan : fans)
    {
        if(fan.toMap().value("id").toString() == id) from = order.size();
        order.append(fan.toMap().value("id").toString());
    }

    if(from < 0 || (step != -1 && step != 1))
    {
        return;
    }

    bool pump = fans[from].toMap().value("pump").toBool();
    for(int to = from + step; to >= 0 && to < order.size(); to += step)
    {
        if(fans[to].toMap().value("pump").toBool() == pump)
        {
            order.swapItemsAt(from, to);
            TrapShackTheme::Settings()->setValue("fans/order", order);
            emit fansChanged();
            return;
        }
    }
}

void TrapShackBridge::renameFan(const QString& id, const QString& name)
{
    QJsonObject changes;
    changes["name"] = name.trimmed().left(40);     /* empty: back to its own name */
    window->FansPage()->SendFanFromApp(id, changes);
}

QString TrapShackBridge::FanPreset() const   { return(window->FansPage()->LastStatus().value("preset").toString("balanced")); }
bool    TrapShackBridge::FansEnabled() const { return(window->FansPage()->LastStatus().value("enabled").toBool(true)); }
bool    TrapShackBridge::FanSync() const     { return(window->FansPage()->LastStatus().value("sync_rpm").toBool(false)); }
QString TrapShackBridge::CpuName() const     { return(window->FansPage()->LastStatus().value("cpu_name").toString()); }
QString TrapShackBridge::GpuName() const     { return(window->FansPage()->LastStatus().value("gpu_name").toString()); }
QString TrapShackBridge::FansProblem() const     { return(window->FansPage()->UnavailableTitle()); }
QString TrapShackBridge::FansProblemText() const { return(window->FansPage()->UnavailableText()); }
QString TrapShackBridge::FansNote() const        { return(window->FansPage()->LastStatus().value("error").toString()); }

/* A reading of the fan engine; -1: none */
static double Reading(const QJsonObject& status, const char* name)
{
    return(status.value(name).toDouble(-1.0));
}

double TrapShackBridge::CpuTemp() const     { return(Reading(window->FansPage()->LastStatus(), "cpu")); }
double TrapShackBridge::GpuTemp() const     { return(Reading(window->FansPage()->LastStatus(), "gpu")); }
double TrapShackBridge::CpuLoad() const     { return(Reading(window->FansPage()->LastStatus(), "cpu_load")); }
double TrapShackBridge::GpuLoad() const     { return(Reading(window->FansPage()->LastStatus(), "gpu_load")); }
double TrapShackBridge::LiquidTemp() const  { return(Reading(window->FansPage()->LastStatus(), "liquid")); }

/*---------------------------------------------------------*\
| App                                                       |
\*---------------------------------------------------------*/
bool    TrapShackBridge::ServiceOn() const     { return(window->IsServiceMode()); }
QString TrapShackBridge::Version() const       { return(TrapShackUpdater::CurrentVersion()); }
QString TrapShackBridge::UpdateVersion() const { return(window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE ? window->UpdateVersion() : QString()); }

void TrapShackBridge::SetHealth(const QString& text, const QString& action, const QString& second)
{
    if(text == health_text && action == health_action && second == health_second)
    {
        return;
    }

    health_text   = text;
    health_action = action;
    health_second = second;
    emit healthChanged();
}

/*---------------------------------------------------------*\
| Actions                                                   |
\*---------------------------------------------------------*/
void TrapShackBridge::applyColor(const QColor& color)   { window->LightingPage()->ApplyQuickColor(color); }
void TrapShackBridge::applyEffect(int effect)           { window->LightingPage()->ApplyEffectId(effect); }
void TrapShackBridge::setBrightness(int value)          { window->LightingPage()->SetBrightness(value); }
void TrapShackBridge::pickColor(const QColor& color)    { window->LightingPage()->PickColorLive(color); }
void TrapShackBridge::setTarget(const QString& key, bool included) { window->LightingPage()->SetDeviceIncluded(key, included); }
QStringList TrapShackBridge::RecentColors() const       { return(window->LightingPage()->RecentColors()); }

QVariantList TrapShackBridge::Targets() const
{
    QVariantList list;

    for(RGBController* controller : window->Controllers())
    {
        QString key = QString::fromStdString(TrapShackLighting::ControllerKey(controller));

        QVariantMap item;
        item["key"]      = key;
        item["name"]     = TrapShackNames::Name(controller);
        item["kind"]     = DeviceKind(controller->GetDeviceType());
        item["included"] = window->LightingPage()->DeviceIncluded(key);
        list.append(item);
    }

    return(list);
}

QVariantList TrapShackBridge::QuickLooks() const        { return(TrapShackProfilesPage::QuickLooks()); }
void TrapShackBridge::applyQuickLook(int index)         { window->ProfilesPage()->ApplyQuickLook(index); emit toast(QString("Look applied to %1 devices").arg(window->Controllers().size())); }
void TrapShackBridge::applyProfile(const QString& name) { window->ApplyProfile(name.toStdString()); emit toast(QString("%1 applied").arg(name)); }
void TrapShackBridge::deleteProfile(const QString& name){ window->DeleteProfile(name.toStdString()); emit toast(QString("%1 deleted").arg(name)); }

QString TrapShackBridge::renameProfile(const QString& old_name, const QString& name)
{
    QString error;
    if(window->RenameProfile(old_name.toStdString(), name.toStdString(), &error))
    {
        emit toast(QString("Renamed to %1").arg(name.trimmed()));
        return(QString());
    }
    return(error);
}

QString TrapShackBridge::saveProfile(const QString& name)
{
    QString error;
    if(window->SaveCurrentAsProfile(name.trimmed().toStdString(), &error))
    {
        emit toast(QString("%1 saved").arg(name.trimmed()));
        return(QString());
    }
    return(error.isEmpty() ? QString("Couldn't save that look") : error);
}

QVariantList TrapShackBridge::Profiles() const
{
    QVariantList list;
    std::string  active  = window->ActiveProfile();
    std::string  startup = window->StartupProfile();

    for(const std::string& name : window->UserProfiles())
    {
        QVariantMap item;
        item["name"]    = QString::fromStdString(name);
        item["active"]  = (name == active);
        item["startup"] = (name == startup);
        list.append(item);
    }

    return(list);
}

bool TrapShackBridge::CustomFrame() const   { return(window->CustomFrame() || TrapShackSmokeTest::Enabled()); }
bool TrapShackBridge::SoftwareRendering() const
{
    return(QQuickWindow::graphicsApi() == QSGRendererInterface::Software || qEnvironmentVariable("QT_QUICK_BACKEND") == "software");
}

bool TrapShackBridge::Maximized() const     { return(window->isMaximized()); }
bool TrapShackBridge::MaxHover() const      { return(window->MaxButtonHover()); }
/*---------------------------------------------------------*\
| The open device's page                                    |
\*---------------------------------------------------------*/
QVariantMap TrapShackBridge::Device() const
{
    QVariantMap          out;
    TrapShackDeviceView* view       = window->DevicesPage()->OpenView();
    RGBController*       controller = view ? view->Controller() : nullptr;

    if(controller == nullptr)
    {
        return(out);
    }

    out["name"]          = TrapShackNames::Name(controller);
    out["originalName"]  = TrapShackNames::OriginalName(controller);
    out["vendor"]        = QString::fromStdString(controller->GetVendor());

    QVariantList details;
    auto detail = [&details](const QString& label, const std::string& value)
    {
        if(!value.empty()) details.append(QVariantMap({ { "label", label }, { "value", QString::fromStdString(value) } }));
    };
    detail("Name",        controller->GetName());
    detail("Vendor",      controller->GetVendor());
    detail("Type",        RGBController::DeviceTypeToString(controller->GetDeviceType()));
    detail("Description", controller->GetDescription());
    detail("Version",     controller->GetVersion());
    detail("Location",    controller->GetLocation());
    detail("Serial",      controller->GetSerial());
    out["details"]       = details;
    out["canPaint"]      = view->AppCanPaint();
    out["followsLook"]   = window->LightingPage()->DeviceIncluded(QString::fromStdString(TrapShackLighting::ControllerKey(controller)));
    out["type"]          = QString::fromStdString(RGBController::DeviceTypeToString(controller->GetDeviceType()));
    out["kind"]          = DeviceKind(controller->GetDeviceType());
    out["leds"]          = (int)controller->GetLEDCount();
    out["modes"]         = view->AppModes();
    out["mode"]          = view->AppMode();
    out["modeHint"]      = view->AppModeHint();
    out["takesColor"]    = view->AppTakesColor();
    out["color"]         = view->AppColor();
    out["hasBrightness"] = view->AppHasBrightness();
    out["brightness"]    = view->AppBrightness();
    out["hasSpeed"]      = view->AppHasSpeed();
    out["speed"]         = view->AppSpeed();
    out["zones"]         = view->AppZones();
    return(out);
}

QStringList TrapShackBridge::deviceLeds() const
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    return(view ? view->AppLeds() : QStringList());
}

#define WITH_VIEW(call) if(TrapShackDeviceView* view = window->DevicesPage()->OpenView()) { view->call; }
void TrapShackBridge::setDeviceMode(int mode)               { WITH_VIEW(AppSelectMode(mode)) }
void TrapShackBridge::setDeviceColor(const QColor& color)   { WITH_VIEW(AppSetColor(color)) }
void TrapShackBridge::setDeviceBrightness(int value)        { WITH_VIEW(AppSetBrightness(value)) }
void TrapShackBridge::setDeviceSpeed(int value)             { WITH_VIEW(AppSetSpeed(value)) }
void TrapShackBridge::paintLeds(const QVariantList& leds, const QColor& color)
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view == nullptr || view->Controller() == nullptr)
    {
        return;
    }

    /* A painted device keeps its own colours: the main look (and its
       moving effects) leave it alone until you hand it back */
    QString key = QString::fromStdString(TrapShackLighting::ControllerKey(view->Controller()));
    if(window->LightingPage()->DeviceIncluded(key))
    {
        window->LightingPage()->SetDeviceIncluded(key, false);
        emit targetsChanged();
        emit deviceChanged();
        emit toast(TrapShackNames::Name(view->Controller()) + " keeps its own colours now");
    }

    view->AppPaint(leds, color);
}

void TrapShackBridge::followMainLook()
{
    TrapShackDeviceView* view = window->DevicesPage()->OpenView();
    if(view == nullptr || view->Controller() == nullptr)
    {
        return;
    }
    QString key = QString::fromStdString(TrapShackLighting::ControllerKey(view->Controller()));
    window->LightingPage()->SetDeviceIncluded(key, true);
    emit targetsChanged();
    emit deviceChanged();
    emit toast(TrapShackNames::Name(view->Controller()) + " follows the main look again");
}
void TrapShackBridge::deviceColorEverywhere()               { WITH_VIEW(AppColorEverywhere()) emit toast(QString("Colour applied to %1 devices").arg(window->Controllers().size())); }
void TrapShackBridge::deviceAdvanced()                      { WITH_VIEW(AppAdvanced()) }
#undef WITH_VIEW
void TrapShackBridge::renameDevice(const QString& name)
{
    RGBController* controller = window->DevicesPage()->OpenController();
    if(controller == nullptr) return;
    TrapShackNames::SetName(controller, name.trimmed());
    emit window->DevicesChanged();
    emit deviceChanged();
    emit toast(name.trimmed().isEmpty() ? QString("Name reset") : QString("Renamed to %1").arg(name.trimmed()));
}
void TrapShackBridge::deviceInfo()                          { window->DevicesPage()->InfoOpenDevice(); }

/*---------------------------------------------------------*\
| Settings                                                  |
\*---------------------------------------------------------*/
QVariantMap TrapShackBridge::Settings() const
{
    QVariantMap out;
    QSettings*  ini = TrapShackTheme::Settings();

    out["accent"]          = TrapShackTheme::Get()->Accent();
    out["followLighting"]  = TrapShackLightingPage::AccentFollowsLighting();
    out["gpuDrawing"]      = !ini->value("ui/software", false).toBool();
    out["ownTitleBar"]     = !ini->value("ui/system_titlebar", false).toBool();
#ifdef _WIN32
    out["windows"]         = true;
#else
    out["windows"]         = false;
#endif
    out["syncEffects"]     = window->LightingPage()->SyncEnabled();
    out["fillIn"]          = window->LightingPage()->FillInEnabled();
    out["launchAtLogin"]   = window->LaunchAtLogin();
    out["keepInTray"]      = window->KeepInTray();
    out["autoUpdates"]     = ini->value("updates/auto", true).toBool();

    bool supported = window->ServiceSupported();
    bool busy      = supported && window->ServiceBusy();
    bool installed = supported && window->ServiceInstalled();
    bool running   = window->IsServiceMode();
    out["serviceSupported"] = supported;
    out["serviceBusy"]      = busy;
    out["serviceOn"]        = installed;
    out["serviceText"]      = busy ? QString("Waiting for Windows permission...")
                            : running ? QString("Running. Your lighting is restored at startup and after sleep.")
                            : installed ? QString("Installed but not running. It starts with Windows next time.")
                            : QString("Off. Lighting is only restored while the app is open.");

    QString version = TrapShackUpdater::CurrentVersion();
    out["version"] = (version == "0") ? QString("Development build") : QString("Version ") + version;

    QDateTime last = ini->value("updates/last_check").toDateTime();
    QString   when;
    if(last.isValid())
    {
        qint64 minutes = last.secsTo(QDateTime::currentDateTimeUtc()) / 60;
        when = (minutes < 1) ? QString("just now") : (minutes < 60) ? QString("%1 min ago").arg(minutes)
             : (minutes < 1440) ? QString("%1 h ago").arg(minutes / 60) : last.toLocalTime().toString("d MMM");
    }

    QString text, button = "Check for updates";
    bool    checking = false, available = false;
    switch(window->GetUpdateState())
    {
        case TrapShackWindow::UPDATE_CHECKING:  text = "Checking for a new version..."; checking = true; break;
        case TrapShackWindow::UPDATE_AVAILABLE: text = QString("TrapShack RGB %1 is ready to install.").arg(window->UpdateVersion()); button = "See what's new"; available = true; break;
        case TrapShackWindow::UPDATE_CURRENT:   text = QString("You're on the latest version%1.").arg(when.isEmpty() ? QString() : "  ·  checked " + when); break;
        case TrapShackWindow::UPDATE_FAILED:    text = QString("Couldn't check: %1.").arg(window->UpdateError()); break;
        default: text = when.isEmpty() ? QString("New versions install in about a minute and keep all your settings.") : QString("Last checked %1.").arg(when); break;
    }
    out["updateText"]      = text;
    out["updateButton"]    = button;
    out["updateChecking"]  = checking;
    out["updateAvailable"] = available;
    return(out);
}

/*---------------------------------------------------------*\
| "Match the app to my lighting" with a scene like Rainbow: |
| the accent flows slowly through the scene's own colours.  |
| The interface does the flowing; this gives it the colours |
\*---------------------------------------------------------*/
bool TrapShackBridge::AccentCycles() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    const TrapShackEffect&  effect = TrapShackLighting::Effect(page->CurrentEffect());

    return(TrapShackLightingPage::AccentFollowsLighting() && page->IsOn() && !effect.uses_color && AccentPalette().size() >= 2);
}

QVariantList TrapShackBridge::AccentPalette() const
{
    TrapShackLightingPage*  page   = window->LightingPage();
    int                     effect = page->CurrentEffect();
    QVariantList            list;

    if(TrapShackLighting::Effect(effect).uses_color || !page->IsOn())
    {
        return(list);
    }

    const int    count = 16;
    const double start = TrapShackGlowPreview::PosterTime(effect);
    QColor       first;
    bool         varied = false;

    for(int i = 0; i < count; i++)
    {
        /* Spread over the strip and over time, so both moving rainbows
           and whole-device colour cycles give their full range */
        QColor c = TrapShackGlowPreview::LedColor(effect, page->CurrentColor(), 100, 50, (double)i / count, start + i * 0.7, (unsigned int)i);

        /* Bright enough to read as an accent on a dark app */
        float h = 0, sat = 0, v = 0;
        c.getHsvF(&h, &sat, &v);
        if(v < 0.15f) continue;
        c.setHsvF(h < 0 ? 0 : h, qMin(1.0f, sat), qMax(v, 0.82f));

        if(!first.isValid())                 first = c;
        else if(c.rgb() != first.rgb())     varied = true;

        list.append(c);
    }

    if(!varied)
    {
        list.clear();
    }
    return(list);
}

QVariantList TrapShackBridge::AccentPresets() const
{
    QVariantList list;
    for(const TrapShackAccentPreset& preset : TrapShackTheme::Presets())
    {
        list.append(QVariantMap({ { "name", preset.name }, { "color", preset.color } }));
    }
    return(list);
}

void TrapShackBridge::setSetting(const QString& key, const QVariant& value)
{
    QSettings* ini = TrapShackTheme::Settings();
    bool       on  = value.toBool();

    if(key == "followLighting")      { window->LightingPage()->SetAccentFollowsLighting(on); emit lookChanged(); }
    else if(key == "gpuDrawing")     ini->setValue("ui/software", !on);
    else if(key == "ownTitleBar")    ini->setValue("ui/system_titlebar", !on);
    else if(key == "syncEffects")    window->LightingPage()->SetSyncEnabled(on);
    else if(key == "fillIn")         window->LightingPage()->SetFillInEnabled(on);
    else if(key == "launchAtLogin")  window->SetLaunchAtLogin(on);
    else if(key == "keepInTray")     window->SetKeepInTray(on);
    else if(key == "autoUpdates")    ini->setValue("updates/auto", on);
    else if(key == "serviceOn")      { if(on != window->ServiceInstalled()) window->SetServiceEnabled(on); }

    if(key == "gpuDrawing" || key == "ownTitleBar")
    {
        emit toast("Saved. Applies the next time the app opens");
    }
    emit settingsChanged();
}

void TrapShackBridge::setAccent(const QColor& color)
{
    window->LightingPage()->SetAccentFollowsLighting(false);
    TrapShackTheme::Get()->SetAccent(color);
    emit settingsChanged();
}

void TrapShackBridge::resetAccent()     { setAccent(TrapShackTheme::DefaultAccent()); }

void TrapShackBridge::checkUpdates()
{
    if(window->GetUpdateState() == TrapShackWindow::UPDATE_AVAILABLE) window->ShowUpdate();
    else                                                              window->CheckForUpdates(true);
}

void TrapShackBridge::collectDiagnostics()
{
    QString folder = TrapShackDiagnostics::Collect(window->Controllers());
    if(!folder.isEmpty())
    {
        emit toast("Diagnostics saved to your Desktop");
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

void TrapShackBridge::copyDiagnostics()
{
    QGuiApplication::clipboard()->setText(DiagnosticsText());
    emit toast("Copied. Paste it into your message");
}

QString TrapShackBridge::DiagnosticsText() const
{
    TrapShackDiagnostics::Facts facts;
    QString version = TrapShackUpdater::CurrentVersion();

    facts.version = (version == "0") ? QString("development build") : version;
    facts.service = window->IsServiceMode() ? QString("running, app connected to it")
                  : (window->ServiceSupported() && window->ServiceInstalled()) ? QString("installed, not running")
                  : QString("off");
    facts.fans    = window->FansPage()->LastStatus();
    facts.coolers = window->Screens() ? window->Screens()->Coolers() : QVariantList();
    facts.devices = window->Controllers();
    return(TrapShackDiagnostics::Summary(facts));
}

void TrapShackBridge::openAdvanced(const QString& which)
{
    int page = (which == "engine") ? TrapShackWindow::ADVANCED_ENGINE
             : (which == "network") ? TrapShackWindow::ADVANCED_MANUAL_DEVICES
             : (which == "supported") ? TrapShackWindow::ADVANCED_SUPPORTED_DEVICES : TrapShackWindow::ADVANCED_LOG;
    window->OpenAdvancedPage(page);
}

QVariantList TrapShackBridge::Conflicts() const
{
    /* One process snapshot per refresh, not one per binding that reads it */
    if(conflicts_valid)
    {
        return(conflicts_cache);
    }

    QStringList vendors;
    for(RGBController* controller : window->Controllers())
    {
        vendors.append(QString::fromStdString(controller->GetVendor() + " " + controller->GetName()));
    }

    QVariantList list;
    for(const TrapShackConflicts::App& app : TrapShackConflicts::Running(vendors))
    {
        QVariantMap item;
        item["id"]       = app.id;
        item["name"]     = app.name;
        item["text"]     = app.affects + " " + app.advice;
        item["ignored"]  = app.ignored;
        item["relevant"] = app.relevant;
        item["services"] = app.services.join(", ");
        item["canStop"]  = !app.services.isEmpty() || !app.processes.isEmpty();
        item["programs"] = app.processes.join(",");
        list.append(item);
    }
    conflicts_cache = list;
    conflicts_valid = true;
    return(list);
}

void TrapShackBridge::refreshConflicts()            { conflicts_valid = false; emit conflictsChanged(); }

void TrapShackBridge::ignoreConflict(const QString& id, bool ignored)
{
    TrapShackConflicts::SetIgnored(id, ignored);
    conflicts_valid = false;
    window->DevicesPage()->RefreshNotices();
    emit conflictsChanged();
    emit toast(ignored ? "Ignored. It won't be flagged again" : "Watching it again");
}

void TrapShackBridge::turnOffConflict(const QString& id)
{
    for(const QVariant& value : Conflicts())
    {
        QVariantMap app = value.toMap();
        if(app.value("id").toString() == id)
        {
            /* Its services (stopped, and set to manual unless from ASUS) and its programs (closed) */
            QStringList targets = app.value("services").toString().split(", ", Qt::SkipEmptyParts);
            for(const QString& program : app.value("programs").toString().split(",", Qt::SkipEmptyParts))
            {
                targets.append("proc:" + program);
            }

            TrapShackDiagnostics::TurnOffServices(targets, this, [this]()
            {
                conflicts_valid = false;
                emit conflictsChanged();
                window->DevicesPage()->RefreshNotices();
                window->RescanDevices();
            });
            emit toast("Closing " + app.value("name").toString() + ". Windows will ask for permission");
        }
    }
}

bool TrapShackBridge::DynamicLighting() const
{
#ifdef _WIN32
    QSettings lighting("HKEY_CURRENT_USER\\Software\\Microsoft\\Lighting", QSettings::NativeFormat);
    return(lighting.value("AmbientLightingEnabled", 0).toInt() != 0);
#else
    return(false);
#endif
}

void TrapShackBridge::showWelcome()                 { emit welcomeRequested(); }

void TrapShackBridge::copyText(const QString& text)
{
    QGuiApplication::clipboard()->setText(text);
    emit toast("Copied");
}

void TrapShackBridge::finishWelcome(bool service, const QString& fans)
{
    TrapShackTheme::Settings()->setValue("setup/done", true);
    TrapShackTheme::Settings()->sync();

    if(fans == "bios")      setFansEnabled(false);
    else if(!fans.isEmpty()) { setFansEnabled(true); setFanPreset(fans); }

    if(service && window->ServiceSupported() && !window->ServiceInstalled())
    {
        window->SetServiceEnabled(true);
    }
}

bool TrapShackBridge::openDeviceKind(const QString& kind)
{
    /* The fans picture stands for whatever lights them */
    QStringList wanted = (kind == "fans") ? QStringList({ "cooler", "strip", "light", "case" })
                       : (kind == "mouse") ? QStringList({ "mouse", "mousemat" })
                       : (kind == "strip") ? QStringList({ "strip", "light" }) : QStringList({ kind });
    int index = 0;

    for(RGBController* controller : window->Controllers())
    {
        if(wanted.contains(DeviceKind(controller->GetDeviceType())))
        {
            return(window->OpenDeviceAt(index));
        }
        index++;
    }

    return(false);
}

void TrapShackBridge::minimize()            { window->showMinimized(); }
void TrapShackBridge::toggleMaximize()      { window->ToggleMaximized(); }
void TrapShackBridge::closeWindow()         { window->close(); }

static QRectF RectFrom(const QVariant& value)
{
    QVariantList r = value.toList();
    return((r.size() == 4) ? QRectF(r[0].toReal(), r[1].toReal(), r[2].toReal(), r[3].toReal()) : QRectF());
}

void TrapShackBridge::setTitleBar(qreal height, const QVariantList& holes, const QVariantList& max_rect)
{
    QVector<QRectF> rects;
    for(const QVariant& hole : holes) rects.append(RectFrom(hole));
    window->SetTitleBarLayout(height, rects, RectFrom(max_rect));
}

QVariant TrapShackBridge::uiSetting(const QString& key, const QVariant& fallback) const
{
    return(TrapShackTheme::Settings()->value("ui/" + key, fallback));
}

void TrapShackBridge::setUiSetting(const QString& key, const QVariant& value)
{
    TrapShackTheme::Settings()->setValue("ui/" + key, value);
}

void TrapShackBridge::setSpeed(int value)               { window->LightingPage()->SetSpeed(value); }
void TrapShackBridge::power()                           { window->LightingPage()->Power(); }
void TrapShackBridge::openPage(const QString& page)     { window->ShowClassicPage(page); }
void TrapShackBridge::rescan()                          { rescan_toast = true; emit devicesChanged(); window->RescanDevices(); }
void TrapShackBridge::setFanPreset(const QString& key)  { window->FansPage()->SetPresetFromApp(key); if(!key.isEmpty()) emit toast(key.left(1).toUpper() + key.mid(1) + " fan preset on"); }
void TrapShackBridge::identifyFan(const QString& id)    { window->FansPage()->IdentifyFromApp(id); }
void TrapShackBridge::healthRun()                       { window->HealthRun(false); }
void TrapShackBridge::healthRunSecond()                 { window->HealthRun(true); }
void TrapShackBridge::healthDismiss()                   { window->HealthDismiss(); }
void TrapShackBridge::showUpdate()                      { window->ShowUpdate(); }
void TrapShackBridge::pollFans()                        { window->FansPage()->PollOnce(); }

void TrapShackBridge::openDevice(int index)
{
    window->OpenDeviceAt(index);
}

void TrapShackBridge::setCoolerPreset(const QString& cooler, const QString& preset)
{
    for(const QVariant& entry : Fans())
    {
        const QString id = entry.toMap().value("id").toString();
        if(id.startsWith(cooler + ":"))
        {
            window->FansPage()->SendFanFromApp(id, QJsonObject { { "preset", preset } });
        }
    }
    pollFans();
}

void TrapShackBridge::setFansEnabled(bool on)
{
    QJsonObject command;
    command["cmd"]     = QString("set");
    command["enabled"] = on;
    window->FansPage()->SendCommand(command);
}

void TrapShackBridge::setFanSync(bool on)
{
    QJsonObject command;
    command["cmd"]      = QString("set");
    command["sync_rpm"] = on;
    window->FansPage()->SendCommand(command);
}

QVariantList TrapShackBridge::presetCurve(const QString& key, const QString& source) const
{
    QVariantList list;
    for(const QPointF& point : TrapShackFansPage::PresetCurve((key == "custom" || key == "full") ? QString("balanced") : key, source))
    {
        list.append(QVariantMap({ { "t", point.x() }, { "p", point.y() } }));
    }
    return(list);
}

static QJsonArray CurveJson(const QVariantList& points)
{
    QJsonArray array;
    for(const QVariant& point : points)
    {
        QVariantMap pair = point.toMap();
        if(pair.contains("t") && pair.contains("p")) array.append(QJsonArray({ qBound(0.0, pair.value("t").toDouble(), 110.0), qBound(0.0, pair.value("p").toDouble(), 100.0) }));
    }
    return(array);
}

void TrapShackBridge::setFanMode(const QString& id, const QString& mode, const QVariantList& curve)
{
    QJsonObject changes;
    changes["mode"] = mode;
    if(mode == "curve" && !curve.isEmpty()) changes["curve"] = CurveJson(curve);
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setFanCurve(const QString& id, const QVariantList& curve)
{
    QJsonObject changes;
    changes["mode"]  = QString("curve");
    changes["curve"] = CurveJson(curve);
    window->FansPage()->SendFanFromApp(id, changes);
    emit toast("Fan curve saved");
}

void TrapShackBridge::setFanFixed(const QString& id, int percent)
{
    QJsonObject changes;
    changes["mode"]  = QString("fixed");
    changes["fixed"] = qBound(0, percent, 100);
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setFanFollow(const QString& id, const QString& source)
{
    QJsonObject changes;
    changes["source"] = source;
    window->FansPage()->SendFanFromApp(id, changes);
}

void TrapShackBridge::setClassicArea(qreal x, qreal y, qreal width, qreal height)
{
    window->SetClassicArea(QRectF(x, y, width, height));
}
